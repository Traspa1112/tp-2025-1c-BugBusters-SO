#include <swap.h>

pthread_mutex_t mtx_swapfile;
t_bitarray * bitmap_swap; // Tiene el estado de los espacios para paginas del swap: 0 esta libre, 1 esta en uso
void * mapeo_swap;

uint32_t swap_paginas_totales;

pthread_mutex_t mtx_reserva_swap;
uint32_t swap_paginas_disponibles;

void inicializar_swap() {
    if (memconfig.tamanio_swap % memconfig.tamanio_pagina != 0) {
        log_error_and_abort(logger, "[SWAP] - El tamanio de swap debe ser divisible por el tamanio de pagina");
        return;
    }

    swap_paginas_totales = memconfig.tamanio_swap / memconfig.tamanio_pagina;
    swap_paginas_disponibles = swap_paginas_totales;

    size_t tamanio_bitarray = round_up_division(swap_paginas_totales, (uint32_t)8U);
    char * bitarray = calloc(tamanio_bitarray, 1);

    if (bitarray == NULL) {
        log_error_and_abort(logger, "[SWAP] - No hay memoria suficiente para crear el bitmap de swap");
        return;
    }

    bitmap_swap = bitarray_create_with_mode(bitarray, tamanio_bitarray, LSB_FIRST);

    // Si existe el archivo de swap, lo sobreescribo
    FILE * swap = fopen(memconfig.direccion_archivo_swap, "w+");
    if (swap == NULL) {
        log_error_and_abort(logger, "[SWAP] - Error al crear el archivo de swap");
        return;
    }
    int fildes = fileno(swap);
    if (fildes == -1) {
        log_error_and_abort(logger, "[SWAP] - Error al obtener el file descriptor del archivo de swap");
        return;
    }
    if (ftruncate(fildes, memconfig.tamanio_swap) == -1) {
        log_error_and_abort(logger, "[SWAP] - Error al agrandar el archivo de swap");
        return;
    }
    mapeo_swap = mmap(NULL, memconfig.tamanio_swap, PROT_WRITE | PROT_READ, MAP_SHARED, fildes, 0);
    if (mapeo_swap == MAP_FAILED) {
        log_error_and_abort(logger, "[SWAP] - Error al crear el mapeo del swap");
        return;
    }
    fclose(swap);

    if (pthread_mutex_init(&mtx_swapfile, NULL) != 0) {
        log_error_and_abort(logger, "[SWAP] - Error al inicializar el mutex de swapfile");
        return;
    }
    if (pthread_mutex_init(&mtx_reserva_swap, NULL) != 0) {
        log_error_and_abort(logger, "[SWAP] - Error al inicializar el mutex de reserva de swapfile");
        return;
    }
}

void finalizar_swap() {
    bitarray_destroy(bitmap_swap);
    pthread_mutex_destroy(&mtx_swapfile);
    pthread_mutex_destroy(&mtx_reserva_swap);
    munmap(mapeo_swap, memconfig.tamanio_swap);
}

uint8_t recuperar_proceso_de_swap(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    pthread_mutex_lock(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - Se intento escribir el espacio de usuario de un proceso que no se creo");
        return (uint8_t)0U;
    }

    pthread_mutex_lock(&(proceso->mtx_proceso));

    if (proceso->esta_en_memoria) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[SWAP] - Se intento recuperar de swap un proceso que ya esta en la memoria principal");
        return (uint8_t)0U;
    }

    if (!reservar_frames(proceso->cantidad_paginas)) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        return (uint8_t)0U;
    }

    proceso->metricas->subidas_memoria++;

    t_operacion_tabla_argumentos * operacion = (t_operacion_tabla_argumentos *)malloc(sizeof(t_operacion_tabla_argumentos));
    if (operacion == NULL) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[SWAP] - No hay suficiente memoria para la estructura de la operacion");
        return (uint8_t)0U;
    }
    operacion->op = traer_de_swap;

    pthread_mutex_lock(&mtx_swapfile);
    recorrer_tablas_y_realizar_operacion(proceso->tabla_inicial, (uint32_t)1U, operacion);
    msync(mapeo_swap, memconfig.tamanio_swap, MS_SYNC);
    pthread_mutex_unlock(&mtx_swapfile);

    free(operacion);

    proceso->esta_en_memoria = true;

    disponibilizar_swap(proceso->cantidad_paginas);

    pthread_mutex_unlock(&(proceso->mtx_proceso));

    espero_retardo_memoria();
    espero_retardo_swap();

    return (uint8_t)1U;
}

uint8_t enviar_proceso_a_swap(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    pthread_mutex_lock(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - Se intento escribir el espacio de usuario de un proceso que no se creo");
        return (uint8_t)0U;
    }

    pthread_mutex_lock(&(proceso->mtx_proceso));

    if (!proceso->esta_en_memoria) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[SWAP] - Se intento mandar a swap un proceso que ya estaba suspendido");
        return (uint8_t)0U;
    }

    if (!reservar_swap(proceso->cantidad_paginas)) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        return (uint8_t)0U;
    }

    proceso->metricas->bajadas_swap++;

    t_operacion_tabla_argumentos * operacion = (t_operacion_tabla_argumentos *)malloc(sizeof(t_operacion_tabla_argumentos));
    if (operacion == NULL) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[SWAP] - No hay suficiente memoria para la estructura de la operacion");
        return (uint8_t)0U;
    }
    operacion->op = llevar_a_swap;

    pthread_mutex_lock(&mtx_swapfile);
    recorrer_tablas_y_realizar_operacion(proceso->tabla_inicial, (uint32_t)1U, operacion);
    msync(mapeo_swap, memconfig.tamanio_swap, MS_SYNC);
    pthread_mutex_unlock(&mtx_swapfile);

    disponibilizar_frames(proceso->cantidad_paginas);

    proceso->esta_en_memoria = false;

    free(operacion);

    pthread_mutex_unlock(&(proceso->mtx_proceso));

    espero_retardo_memoria();
    espero_retardo_swap();

    return (uint8_t)1U;
}

void llevar_a_swap(void * _, uint32_t * pagina) {
    // Calculo el puntero a la memoria donde esta el frame
    void * frame = calcular_puntero_con_frame(*pagina);
    uint32_t offset_swap = asignar_bitmap_swap();

    memcpy(mapeo_swap + (offset_swap * memconfig.tamanio_pagina), frame, memconfig.tamanio_pagina);

    // Libero el frame del bitmap
    liberar_frame(*pagina);

    // Guardo la ubicacion en swap en la tabla de paginas
    *pagina = offset_swap;
}

void traer_de_swap(void * _, uint32_t * pagina) {
    uint32_t frame_asignado = asignar_frame();
    void * frame = calcular_puntero_con_frame(frame_asignado);

    memcpy(frame, mapeo_swap + ((*pagina) * memconfig.tamanio_pagina), memconfig.tamanio_pagina);

    liberar_bitmap_swap(*pagina);

    *pagina = frame_asignado;
}

void liberar_proceso_swap(t_proceso * proceso) {
    pthread_mutex_lock(&mtx_swapfile);
    destruir_tablas_y_liberar(proceso->tabla_inicial, (uint32_t)1U, liberar_bitmap_swap);
    pthread_mutex_unlock(&mtx_swapfile);

    disponibilizar_swap(proceso->cantidad_paginas);
}

uint8_t reservar_swap(uint32_t paginas) {
    pthread_mutex_lock(&mtx_reserva_swap);
    if (paginas > swap_paginas_disponibles) {
        pthread_mutex_unlock(&mtx_reserva_swap);
        log_warning(logger, "[SWAP] - No se cuenta con el espacio de swap necesario para recuperar el proceso a swap");
        return (uint8_t)0U;
    }
    swap_paginas_disponibles -= paginas;
    pthread_mutex_unlock(&mtx_reserva_swap);
    return (uint8_t)1U;
}

void disponibilizar_swap(uint32_t paginas) {
    pthread_mutex_lock(&mtx_reserva_swap);
    swap_paginas_disponibles += paginas;
    pthread_mutex_unlock(&mtx_reserva_swap);
}

uint32_t asignar_bitmap_swap() {
    uint32_t i = 0;

    // Busco un espacio libre en swap
    while (bitarray_test_bit(bitmap_swap, i) && i < swap_paginas_totales) {
        i++;
    }

    // Si no lo encuentro, aborto
    if (i == frames_totales) {
        log_error_and_abort(logger, "[SWAP] - No se pudo asignar la pagina a un espacio de swap");
        return UINT32_MAX;
    }

    // Si lo encuentro cambio el bit en el bitmap
    bitarray_set_bit(bitmap_swap, i);
    return i;
}

void liberar_bitmap_swap(uint32_t i) {
    bitarray_clean_bit(bitmap_swap, i);
}

void espero_retardo_swap() {
    usleep(memconfig.retardo_swap * 1000);
}
