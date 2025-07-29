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
    }

    swap_paginas_totales = memconfig.tamanio_swap / memconfig.tamanio_pagina;
    swap_paginas_disponibles = swap_paginas_totales;

    size_t tamanio_bitarray = round_up_division(swap_paginas_totales, (uint32_t)8U);
    char * bitarray = calloc(1, tamanio_bitarray);
    if (bitarray == NULL) {
        log_error_and_abort(logger, "[SWAP] - No hay memoria suficiente para crear el bitmap de swap");
    }

    bitmap_swap = bitarray_create_with_mode(bitarray, tamanio_bitarray, LSB_FIRST);
    if (bitmap_frames == NULL) {
        log_error_and_abort(logger, "[SWAP] - No se logro crear el bitmap de swap");
    }

    // Si existe el archivo de swap, lo sobreescribo
    FILE * swap = fopen(memconfig.direccion_archivo_swap, "w+");
    if (swap == NULL) {
        log_error_and_abort(logger, "[SWAP] - Error al crear el archivo de swap");
    }
    int fildes = fileno(swap);
    if (fildes == -1) {
        log_error_and_abort(logger, "[SWAP] - Error al obtener el file descriptor del archivo de swap");
    }
    if (ftruncate(fildes, memconfig.tamanio_swap) == -1) {
        log_error_and_abort(logger, "[SWAP] - Error al agrandar el archivo de swap");
    }
    mapeo_swap = mmap(NULL, memconfig.tamanio_swap, PROT_WRITE | PROT_READ, MAP_SHARED, fildes, 0);
    if (mapeo_swap == MAP_FAILED) {
        log_error_and_abort(logger, "[SWAP] - Error al crear el mapeo del swap");
    }
    fclose(swap);

    mutex_init_or_error(&mtx_swapfile);
    mutex_init_or_error(&mtx_reserva_swap);
}

void finalizar_swap() {
    free(bitmap_swap->bitarray);
    bitarray_destroy(bitmap_swap);
    pthread_mutex_destroy(&mtx_swapfile);
    pthread_mutex_destroy(&mtx_reserva_swap);
    munmap(mapeo_swap, memconfig.tamanio_swap);
}

uint8_t recuperar_proceso_de_swap(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    if (pid == NULL) {
        log_error_and_abort(logger, "[SWAP] - No hay memoria suficiente para el pid del proceso. PID %u", pid_original);
    }
    mutex_lock_or_error(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    mutex_unlock_or_error(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error(logger, "[SWAP] - Se intento subir desde swap un proceso que no se creo. PID: %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (pthread_mutex_lock(&(proceso->mtx_proceso)) != 0) {
        log_error(logger, "[SWAP] - Ocurrio un error al blockear el mutex de un proceso. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (proceso->esta_en_memoria) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error(logger, "[SWAP] - Se intento recuperar de swap un proceso que ya esta en la memoria principal. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    // Si no hay espacio en memoria para el proceso, devuelvo fallo
    if (!reservar_frames(proceso->cantidad_paginas)) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_warning(logger, "[SWAP] - No se cuenta con el espacio de memoria necesario para subir el proceso desde swap a memoria principal. PID %u. Pag. solicitadas: %u", pid_original, proceso->cantidad_paginas);
        return MEMORY_FAILURE;
    }

    proceso->metricas->subidas_memoria++;

    t_operacion_tabla_argumentos * operacion = (t_operacion_tabla_argumentos *)malloc(sizeof(t_operacion_tabla_argumentos));
    if (operacion == NULL) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[SWAP] - No hay suficiente memoria para la estructura de la operacion al subir desde swap a memoria principal. PID %u", pid_original);
    }
    operacion->op = traer_de_swap;

    mutex_lock_or_error(&mtx_swapfile);
    // Escribo el contenido de las paginas desde el mapeo a la memoria principal, como al traer de swap no se modifica el archivo no es necesario sincronizar el mapa
    recorrer_tablas_y_realizar_operacion(proceso->tabla_inicial, (uint32_t)1U, operacion);
    mutex_unlock_or_error(&mtx_swapfile);

    free(operacion);

    proceso->esta_en_memoria = true;

    disponibilizar_swap(proceso->cantidad_paginas);

    mutex_unlock_or_error(&(proceso->mtx_proceso));

    espero_retardo_memoria();
    espero_retardo_swap();

    return MEMORY_SUCCESS;
}

uint8_t enviar_proceso_a_swap(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    if (pid == NULL) {
        log_error_and_abort(logger, "[SWAP] - No hay memoria suficiente para el pid del proceso. PID %u", pid_original);
    }
    mutex_lock_or_error(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    mutex_unlock_or_error(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error_and_abort(logger, "[SWAP] - Se intento bajar a swap un proceso que no fue creado. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (pthread_mutex_lock(&(proceso->mtx_proceso)) != 0) {
        log_error(logger, "[SWAP] - Ocurrio un error al blockear el mutex de un proceso. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (!proceso->esta_en_memoria) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error(logger, "[SWAP] - Se intento bajar a swap un proceso que ya estaba suspendido. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (!reservar_swap(proceso->cantidad_paginas)) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_warning(logger, "[SWAP] - No se cuenta con el espacio de swap necesario para enviar el proceso a swap. PID %u. Pag. necesarias: %u", pid_original, proceso->cantidad_paginas);
        return MEMORY_FAILURE;
    }

    proceso->metricas->bajadas_swap++;

    t_operacion_tabla_argumentos * operacion = (t_operacion_tabla_argumentos *)malloc(sizeof(t_operacion_tabla_argumentos));
    if (operacion == NULL) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[SWAP] - No hay suficiente memoria para la estructura de la operacion al bajar proceso a swap. PID %u", pid_original);
    }
    operacion->op = llevar_a_swap;

    mutex_lock_or_error(&mtx_swapfile);
    // Copio el contenido de todas las paginas a el mapeo del archivo de swap
    recorrer_tablas_y_realizar_operacion(proceso->tabla_inicial, (uint32_t)1U, operacion);

    // Sincronizo el archivo de swap para que se escriba en disco los cambios del mapeo
    msync(mapeo_swap, memconfig.tamanio_swap, MS_SYNC);
    mutex_unlock_or_error(&mtx_swapfile);

    disponibilizar_frames(proceso->cantidad_paginas);

    proceso->esta_en_memoria = false;

    free(operacion);

    mutex_unlock_or_error(&(proceso->mtx_proceso));

    espero_retardo_memoria();
    espero_retardo_swap();

    return MEMORY_SUCCESS;
}

void llevar_a_swap(void * _, uint32_t * frame_int) {
    // Calculo el puntero a la memoria donde esta el frame
    void * frame_ptr = calcular_puntero_con_frame(*frame_int);
    uint32_t offset_swap = asignar_bitmap_swap();

    memcpy(mapeo_swap + (offset_swap * memconfig.tamanio_pagina), frame_ptr, memconfig.tamanio_pagina);

    // Libero el frame del bitmap
    liberar_frame(*frame_int);

    // Guardo la ubicacion en swap en la tabla de paginas
    *frame_int = offset_swap;
}

void traer_de_swap(void * _, uint32_t * offset_swap) {
    uint32_t frame_int = asignar_frame();
    void * frame_ptr = calcular_puntero_con_frame(frame_int);

    memcpy(frame_ptr, mapeo_swap + ((*offset_swap) * memconfig.tamanio_pagina), memconfig.tamanio_pagina);

    liberar_bitmap_swap(*offset_swap);

    *offset_swap = frame_int;
}

void liberar_proceso_swap(t_proceso * proceso) {
    mutex_lock_or_error(&mtx_swapfile);
    // Como estoy liberando el bitmap nada mas, no es necesario sincrinizar el mapeo
    destruir_tablas_y_liberar(proceso->tabla_inicial, (uint32_t)1U, liberar_bitmap_swap);
    mutex_unlock_or_error(&mtx_swapfile);

    disponibilizar_swap(proceso->cantidad_paginas);
}

bool reservar_swap(uint32_t paginas) {
    mutex_lock_or_error(&mtx_reserva_swap);
    if (paginas > swap_paginas_disponibles) {
        mutex_unlock_or_error(&mtx_reserva_swap);
        return false;
    }
    swap_paginas_disponibles -= paginas;
    pthread_mutex_unlock(&mtx_reserva_swap);
    return true;
}

void disponibilizar_swap(uint32_t paginas) {
    mutex_lock_or_error(&mtx_reserva_swap);
    swap_paginas_disponibles += paginas;
    mutex_unlock_or_error(&mtx_reserva_swap);
}

uint32_t asignar_bitmap_swap() {
    uint32_t i = 0;

    // Busco un espacio libre en swap
    while (bitarray_test_bit(bitmap_swap, i) && i < swap_paginas_totales) {
        i++;
    }

    // Si no lo encuentro, aborto ya que deberia estar reservado
    if (i == swap_paginas_totales) {
        log_error_and_abort(logger, "[SWAP] - No se pudo asignar una pagina a un espacio de swap");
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
