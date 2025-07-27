#include <memoria.h>

void * memoria_principal;

pthread_mutex_t mtx_bitmap_frames;
t_bitarray * bitmap_frames; // Tiene el estado de los frames: 0 esta libre, 1 esta en uso

uint32_t frames_totales;
uint32_t max_paginas_por_proceso;

pthread_mutex_t mtx_reserva_frames;
uint32_t frames_disponibles;

t_memconfig memconfig; // Tiene la configuracion de la memoria

pthread_mutex_t mtx_diccionario_procesos;
t_dictionary * procesos; // procesos[pid]

/*
  /$$$$$$  /$$$$$$$$ /$$$$$$$$ /$$   /$$ /$$$$$$$
 /$$__  $$| $$_____/|__  $$__/| $$  | $$| $$__  $$
| $$  \__/| $$         | $$   | $$  | $$| $$  \ $$
|  $$$$$$ | $$$$$      | $$   | $$  | $$| $$$$$$$/
 \____  $$| $$__/      | $$   | $$  | $$| $$____/
 /$$  \ $$| $$         | $$   | $$  | $$| $$
|  $$$$$$/| $$$$$$$$   | $$   |  $$$$$$/| $$
 \______/ |________/   |__/    \______/ |__/
*/

void inicializar_memoria() {
    memoria_principal = calloc(memconfig.tamanio_memoria, 1);

    if (memoria_principal == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No se logro reservar la memoria principal");
    }

    if (memconfig.tamanio_pagina == 0) {
        log_error_and_abort(logger, "[MEMORIA] - El tamanio de la pagina debe ser mayor a 0");
    }
    if (memconfig.tamanio_memoria % memconfig.tamanio_pagina != 0) {
        log_error_and_abort(logger, "[MEMORIA] - El tamanio de memoria debe ser divisible por el tamanio de pagina");
    }

    procesos = dictionary_create();
    if (procesos == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No se logro crear el diccionario de procesos");
    }

    frames_totales = memconfig.tamanio_memoria / memconfig.tamanio_pagina;
    frames_disponibles = frames_totales;

    max_paginas_por_proceso = uint_pow((uint32_t)memconfig.entradas_por_tabla, (uint32_t)memconfig.cantidad_niveles);

    size_t tamanio_bitarray = round_up_division(frames_totales, (uint32_t)8U);
    char * bitarray = calloc(tamanio_bitarray, 1);
    if (bitarray == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear el bitmap de frames");
    }

    bitmap_frames = bitarray_create_with_mode(bitarray, tamanio_bitarray, LSB_FIRST);
    if (bitmap_frames == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No se logro crear el bitmap de frames");
    }

    mutex_init_or_error(&mtx_reserva_frames);
    mutex_init_or_error(&mtx_bitmap_frames);
    mutex_init_or_error(&mtx_diccionario_procesos);
}

void finalizar_memoria() {
    t_list * aux = dictionary_elements(procesos);
    t_list_iterator * it = list_iterator_create(aux);
    while (list_iterator_has_next(it)) {
        t_proceso * proceso = list_iterator_next(it);
        // Como se destruyen los bitmaps y demas, no hace falta actualizarlos dependiendo en memoria o swap
        liberar_estructura_proceso(proceso, liberar_proceso_memoria);
    }
    list_iterator_destroy(it);
    list_destroy(aux);
    dictionary_destroy(procesos);

    free(bitmap_frames->bitarray);
    bitarray_destroy(bitmap_frames);
    pthread_mutex_destroy(&mtx_bitmap_frames);
    pthread_mutex_destroy(&mtx_diccionario_procesos);
    pthread_mutex_destroy(&mtx_reserva_frames);
    free(memoria_principal);
}

/*
  /$$$$$$  /$$$$$$$  /$$   /$$
 /$$__  $$| $$__  $$| $$  | $$
| $$  \__/| $$  \ $$| $$  | $$
| $$      | $$$$$$$/| $$  | $$
| $$      | $$____/ | $$  | $$
| $$    $$| $$      | $$  | $$
|  $$$$$$/| $$      |  $$$$$$/
 \______/ |__/       \______/
*/

uint8_t lectura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, uint32_t longitud_contenido, void ** return_val) {
    if ((offset + longitud_contenido) > memconfig.tamanio_pagina) {
        log_error(logger, "[MEMORIA] - Se intento leer en espacio de memoria más alla del frame solicitado. PID: %u. Frame: %u. Offset: %u. Tamanio Pagina: %d", pid_original, frame, offset, memconfig.tamanio_pagina);
        return MEMORY_FAILURE;
    }

    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    if (pid == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para el pid del proceso. PID %u", pid_original);
    }
    mutex_lock_or_error(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    mutex_unlock_or_error(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento leer el espacio de usuario de un proceso que no se creó. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (pthread_mutex_lock(&(proceso->mtx_proceso)) != 0) {
        log_error(logger, "[MEMORIA] - Ocurrio un error al blockear el mutex de un proceso. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (!proceso->esta_en_memoria) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error(logger, "[MEMORIA] - Se intento leer el espacio de usuario de un proceso que no está en memoria. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    proceso->metricas->lecturas_memoria++;

    memcpy(*return_val, calcular_puntero_con_frame(frame) + offset, longitud_contenido);
    mutex_unlock_or_error(&(proceso->mtx_proceso));

    espero_retardo_memoria();

    return MEMORY_SUCCESS;
}

uint8_t escritura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, void * contenido, uint32_t longitud_contenido) {
    if ((offset + longitud_contenido) > memconfig.tamanio_pagina) {
        log_error(logger, "[MEMORIA] - Se intento escribir en espacio de memoria más alla del frame solicitado. PID: %u. Frame: %u. Offset: %u. Tamanio Pagina: %d", pid_original, frame, offset, memconfig.tamanio_pagina);
        return MEMORY_FAILURE;
    }

    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    if (pid == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para el pid del proceso. PID %u", pid_original);
    }
    mutex_lock_or_error(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    mutex_unlock_or_error(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento escribir el espacio de usuario de un proceso que no se creó. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (pthread_mutex_lock(&(proceso->mtx_proceso)) != 0) {
        log_error(logger, "[MEMORIA] - Ocurrio un error al blockear el mutex de un proceso. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (!proceso->esta_en_memoria) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error(logger, "[MEMORIA] - Se intento escribir el espacio de usuario de un proceso que no esta en memoria. PID: %u", pid_original);
        return MEMORY_FAILURE;
    }

    proceso->metricas->escrituras_memoria++;

    void * memoria_a_escribir = calcular_puntero_con_frame(frame) + offset;

    memcpy(memoria_a_escribir, contenido, longitud_contenido);

    mutex_unlock_or_error(&(proceso->mtx_proceso));

    espero_retardo_memoria();

    return MEMORY_SUCCESS;
}

uint8_t recuperar_frame(uint32_t pid_original, uint32_t entradas_tablas[], uint32_t * return_val) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    if (pid == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para el pid del proceso. PID %u", pid_original);
    }
    mutex_lock_or_error(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    mutex_unlock_or_error(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento recuperar la direccion fisica de una pagina de un proceso que no se creo. PID: %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (pthread_mutex_lock(&(proceso->mtx_proceso)) != 0) {
        log_error(logger, "[MEMORIA] - Ocurrio un error al blockear el mutex de un proceso. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (!proceso->esta_en_memoria) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error(logger, "[MEMORIA] - Se intento recuperar la direccion fisica de un proceso que no esta en memoria. PID: %u", pid_original);
        return MEMORY_FAILURE;
    }

    // Voy accediendo a las tablas de paginas (todas menos la ultima que tiene los frames)
    t_tabla_paginas * tabla_actual = proceso->tabla_inicial;
    uint32_t i = 0;
    while (i < memconfig.cantidad_niveles - 1) {
        espero_retardo_memoria();
        proceso->metricas->accesos_tablas++;
        if (tabla_actual->elementos == NULL) {
            mutex_unlock_or_error(&(proceso->mtx_proceso));
            log_error(logger, "[MEMORIA] - Se intento acceder a una tabla de paginas sin entradas. PID: %u. Tabla: %u", pid_original, (i + 1));
            return MEMORY_FAILURE;
        }
        tabla_actual = *(((t_tabla_paginas **)(tabla_actual->elementos)) + entradas_tablas[i]);
        if (tabla_actual == NULL) {
            mutex_unlock_or_error(&(proceso->mtx_proceso));
            log_error(logger, "[MEMORIA] - Se intento acceder a una entrada de una tabla de paginas sin asignar. PID: %u. Tabla: %u. Entrada: %u", pid_original, (i + 1), entradas_tablas[i]);
            return MEMORY_FAILURE;
        }
        i++;
    }

    // Recupero los frames y retorno el requerido
    proceso->metricas->accesos_tablas++;
    uint32_t ** paginas = (uint32_t **)(tabla_actual->elementos);

    uint32_t * entrada_pagina = paginas[entradas_tablas[i]];
    if (entrada_pagina == NULL) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error(logger, "[MEMORIA] - Se intento acceder a una entrada de una tabla de paginas sin asignar. PID: %u. Tabla: %u. Entrada: %u", pid_original, (i + 1), entradas_tablas[i]);
        return MEMORY_FAILURE;
    }

    *return_val = *entrada_pagina;

    pthread_mutex_unlock(&(proceso->mtx_proceso));

    return MEMORY_SUCCESS;
}

// Se debe liberar el char * en return_val
uint8_t recuperar_instruccion(uint32_t pid_original, uint32_t pc, char ** return_val) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    if (pid == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para el pid del proceso. PID %u", pid_original);
    }
    mutex_lock_or_error(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    mutex_unlock_or_error(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento recuperar una instruccion de un proceso que no se creo. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (pthread_mutex_lock(&(proceso->mtx_proceso)) != 0) {
        log_error(logger, "[MEMORIA] - Ocurrio un error al blockear el mutex de un proceso. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (!proceso->esta_en_memoria) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error(logger, "[MEMORIA] - Se intento recuperar una instruccion de un proceso que no esta en memoria. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    proceso->metricas->instrucciones_solicitadas++;

    if (pc >= proceso->cantidad_instrucciones) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error(logger, "[MEMORIA] - El PC es mayor a las instrucciones disponibles del proceso %u, PC: %u", pid_original, pc);
        return MEMORY_FAILURE;
    }

    char * instruccion = proceso->instrucciones[pc];
    size_t longitud_instruccion = strlen(instruccion);

    *return_val = malloc(longitud_instruccion + 1);
    **return_val = '\0';
    strncat(*return_val, instruccion, longitud_instruccion);

    mutex_unlock_or_error(&(proceso->mtx_proceso));

    espero_retardo_memoria();

    return MEMORY_SUCCESS;
}

/*
 /$$   /$$ /$$$$$$$$ /$$$$$$$  /$$   /$$ /$$$$$$$$ /$$
| $$  /$$/| $$_____/| $$__  $$| $$$ | $$| $$_____/| $$
| $$ /$$/ | $$      | $$  \ $$| $$$$| $$| $$      | $$
| $$$$$/  | $$$$$   | $$$$$$$/| $$ $$ $$| $$$$$   | $$
| $$  $$  | $$__/   | $$__  $$| $$  $$$$| $$__/   | $$
| $$\  $$ | $$      | $$  \ $$| $$\  $$$| $$      | $$
| $$ \  $$| $$$$$$$$| $$  | $$| $$ \  $$| $$$$$$$$| $$$$$$$$
|__/  \__/|________/|__/  |__/|__/  \__/|________/|________/
*/

/*
   _____ _____  ______          _____ _____ ____  _   _   _____  _____   ____   _____ ______  _____  ____
  / ____|  __ \|  ____|   /\   / ____|_   _/ __ \| \ | | |  __ \|  __ \ / __ \ / ____|  ____|/ ____|/ __ \
 | |    | |__) | |__     /  \ | |      | || |  | |  \| | | |__) | |__) | |  | | |    | |__  | (___ | |  | |
 | |    |  _  /|  __|   / /\ \| |      | || |  | | . ` | |  ___/|  _  /| |  | | |    |  __|  \___ \| |  | |
 | |____| | \ \| |____ / ____ \ |____ _| || |__| | |\  | | |    | | \ \| |__| | |____| |____ ____) | |__| |
  \_____|_|  \_\______/_/    \_\_____|_____\____/|_| \_| |_|    |_|  \_\\____/ \_____|______|_____/ \____/

*/

uint8_t crear_proceso(uint32_t pid_original, char * codigo, uint32_t tamanio) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    if (pid == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para el pid del proceso. PID %u", pid_original);
    }

    mutex_lock_or_error(&mtx_diccionario_procesos);
    if (dictionary_has_key(procesos, pid)) {
        mutex_unlock_or_error(&mtx_diccionario_procesos);
        log_error(logger, "[MEMORIA] - Se intento crear un proceso que ya se encuentra en memoria. PID %u", pid_original);
        return MEMORY_FAILURE;
    }
    mutex_unlock_or_error(&mtx_diccionario_procesos);

    // Se redondea para arriba el espacio solicitado
    uint32_t cantidad_paginas = round_up_division(tamanio, (uint32_t)memconfig.tamanio_pagina);
    if (cantidad_paginas > max_paginas_por_proceso) {
        log_error(logger, "[MEMORIA] - Se intento crear un proceso que excede la cantidad maxima de paginas. PID %u. Solicitadas:%u. Max:%u", pid_original, cantidad_paginas, max_paginas_por_proceso);
        return MEMORY_FAILURE;
    }

    // Se fija si puede asignar los frames, los reserva si es posible y si no se pudo reservar devuelve fallo
    if (!reservar_frames(cantidad_paginas)) {
        free(pid);
        log_warning(logger, "[MEMORIA] - No se cuenta con el espacio de memoria necesario para cargar el proceso nuevo. PID %u. Pag. solicitadas: %u", pid_original, cantidad_paginas);
        return MEMORY_FAILURE;
    }

    // Crea la estructura principal del proceso
    t_proceso * proceso = (t_proceso *)malloc(sizeof(t_proceso));
    if (proceso == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear la estructura principal del proceso. PID %u", pid_original);
    }

    // Guardo la cantidad de paginas
    proceso->cantidad_paginas = cantidad_paginas;

    // Creo la estructura para guardar las metricas y las inicializo todas
    proceso->metricas = (t_metricas *)malloc(sizeof(t_metricas));
    if (proceso->metricas == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear la estructura de metricas del proceso. PID %u", pid_original);
    }
    inicializar_metricas(proceso->metricas);

    // Leo y guardo las instrucciones
    char * path = malloc(strlen(codigo) + strlen(memconfig.direccion_carpeta_instrucciones) + 1);
    if (path == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para el path a las instrucciones del proceso. PID %u", pid_original);
    }
    *path = '\0';
    strncat(path, memconfig.direccion_carpeta_instrucciones, strlen(memconfig.direccion_carpeta_instrucciones));
    strncat(path, codigo, strlen(codigo));
    proceso->instrucciones = leer_instrucciones(path, &(proceso->cantidad_instrucciones));
    free(path);

    // Creo las tablas de paginas y asigno los frames de la memoria principar
    proceso->tabla_inicial = (t_tabla_paginas *)malloc(sizeof(t_tabla_paginas));
    if (proceso->tabla_inicial == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear la tabla inicial del proceso. PID %u", pid_original);
    }
    if (crear_tablas_y_asignar_frames(proceso->tabla_inicial, cantidad_paginas, 1) != 0) {
        log_error_and_abort(logger, "[MEMORIA] - Hubo un problema al asignar frames al proceso. PID %u", pid_original);
    }

    // Flag de que el proceso tiene asignado frames en la memoria principal
    proceso->esta_en_memoria = true;

    mutex_init_or_error(&(proceso->mtx_proceso));

    // Agrego el proceso al diccionario de procesos
    mutex_lock_or_error(&mtx_diccionario_procesos);
    dictionary_put(procesos, pid, proceso);
    mutex_unlock_or_error(&mtx_diccionario_procesos);

    free(pid);

    espero_retardo_memoria();

    return MEMORY_SUCCESS;
}

char ** leer_instrucciones(char * path, uint32_t * cantidad_instrucciones) {
    FILE * file = fopen(path, "r");
    if (file == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No se pudo abrir el archivo de codigo. Path %s", path);
    }

    uint32_t lineas = (uint32_t)1U; // Se inicia en 1 para tener en cuenta la linea final que no debe tener un salto de linea
    char c;
    // Cuento la cantidad de lineas para saber la cantidad de instrucciones
    for (c = getc(file); c != EOF; c = getc(file)) {
        if (c == '\n') {
            lineas++;
        }
    }
    *cantidad_instrucciones = lineas;

    // Muevo al principio el puntero del archivo
    fseek(file, 0, SEEK_SET);

    // Creo las estructuras para guardar las instrucciones
    char ** instrucciones = (char **)calloc(lineas, sizeof(char *));
    if (instrucciones == NULL) {
        fclose(file);
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para las instrucciones del proceso. Path %s", path);
    }

    // Leo linea por linea el archivo
    char buffer[LINEA_MAXIMA];
    uint32_t i = 0;
    while (fgets(buffer, LINEA_MAXIMA, file)) {
        size_t longitud = strcspn(buffer, "\n");

        // Se asigna solo el espacio que se necesita, se le agrega 1 para agregar \0
        char * instruccion = (char *)malloc((longitud + 1));
        if (instruccion == NULL) {
            fclose(file);
            log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para la instruccion %u del proceso. Path %s", i, path);
        }
        *instruccion = '\0';
        strncat(instruccion, buffer, longitud);

        // Se agrega la instruccion a las instrucciones del proceso
        instrucciones[i] = instruccion;
        i++;
    }
    fclose(file);

    return instrucciones;
}

void inicializar_metricas(t_metricas * metricas) {
    metricas->accesos_tablas = (uint32_t)0U;
    metricas->instrucciones_solicitadas = (uint32_t)0U;
    metricas->bajadas_swap = (uint32_t)0U;
    metricas->subidas_memoria = (uint32_t)1U; // Cuando se crea un proceso se sube a memoria, se inicializa en 1 la metrica
    metricas->lecturas_memoria = (uint32_t)0U;
    metricas->escrituras_memoria = (uint32_t)0U;
}

/**
 * El nivel de la tabla inicial es 1. Devuelve las paginas sin asignar restantes, por lo que al final siempre deberia devolver 0
 * Solo se crean las tablas necesarias.
 */
uint32_t crear_tablas_y_asignar_frames(t_tabla_paginas * tabla_actual, uint32_t cantidad_paginas, uint32_t nivel_tabla) {
    if (nivel_tabla == memconfig.cantidad_niveles) {
        // Reservo memoria para los punteros a los frames
        tabla_actual->elementos = (void **)calloc(memconfig.entradas_por_tabla, sizeof(uint32_t *));
        if (tabla_actual->elementos == NULL) {
            log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar memoria para los punteros de las paginas");
        }
        uint32_t ** paginas = (uint32_t **)tabla_actual->elementos;

        // Asigno cada pagina a un frame tantas veces como entradas pueda tener la tabla o hasta que se asignen todas las paginas
        uint32_t i = 0;
        while (cantidad_paginas && i < memconfig.entradas_por_tabla) {
            uint32_t * pagina = (uint32_t *)malloc(sizeof(uint32_t));
            if (pagina == NULL) {
                log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar memoria para la asignacion de frames de las paginas");
            }
            paginas[i] = pagina;
            uint32_t frame = asignar_frame();
            *pagina = frame;
            cantidad_paginas--;
            i++;
        }
        return cantidad_paginas;
    } else {
        // Reservo memoria para los punteros del siguiente nivel
        tabla_actual->elementos = (void **)calloc(memconfig.entradas_por_tabla, sizeof(t_tabla_paginas *));
        if (tabla_actual->elementos == NULL) {
            log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar memoria para los punteros de las tablas de paginas de nivel %u", nivel_tabla);
        }
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;

        // Creo recursivamente las tablas hijas tantas como entradas pueda tener la tabla o hasta que no haya mas paginas para asignar
        uint32_t i = 0;
        while (cantidad_paginas && i < memconfig.entradas_por_tabla) {
            t_tabla_paginas * tabla_hija = (t_tabla_paginas *)malloc(sizeof(t_tabla_paginas));
            if (tabla_hija == NULL) {
                log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar memoria para los punteros de las tablas de paginas");
            }
            tablas_hijas[i] = tabla_hija;
            cantidad_paginas = crear_tablas_y_asignar_frames(tabla_hija, cantidad_paginas, nivel_tabla + 1);
            i++;
        }
        return cantidad_paginas;
    }
}

/*
  ______ _____ _   _          _      _____ ______         _____ _____ ____  _   _   _____  _____   ____   _____ ______  _____  ____
 |  ____|_   _| \ | |   /\   | |    |_   _|___  /   /\   / ____|_   _/ __ \| \ | | |  __ \|  __ \ / __ \ / ____|  ____|/ ____|/ __ \
 | |__    | | |  \| |  /  \  | |      | |    / /   /  \ | |      | || |  | |  \| | | |__) | |__) | |  | | |    | |__  | (___ | |  | |
 |  __|   | | | . ` | / /\ \ | |      | |   / /   / /\ \| |      | || |  | | . ` | |  ___/|  _  /| |  | | |    |  __|  \___ \| |  | |
 | |     _| |_| |\  |/ ____ \| |____ _| |_ / /__ / ____ \ |____ _| || |__| | |\  | | |    | | \ \| |__| | |____| |____ ____) | |__| |
 |_|    |_____|_| \_/_/    \_\______|_____/_____/_/    \_\_____|_____\____/|_| \_| |_|    |_|  \_\\____/ \_____|______|_____/ \____/

*/

uint8_t liberar_proceso(t_proceso * proceso, t_destructor_proceso destructor) {
    liberar_estructura_proceso(proceso, destructor);

    espero_retardo_memoria();

    return MEMORY_SUCCESS;
}

// El destructor elimina las tablas del proceso y libera la memoria o el espacio de swap dependiendo si esta suspendido o no
void liberar_estructura_proceso(t_proceso * proceso, t_destructor_proceso destructor) {

    destructor(proceso);

    // Libero la tabla inicial
    free(proceso->tabla_inicial);

    // Libero la memoria de las metricas
    free(proceso->metricas);

    // Libero la memoria de las instrucciones
    for (uint32_t i = 0; i < proceso->cantidad_instrucciones; i++) {
        free(proceso->instrucciones[i]);
    }
    free(proceso->instrucciones);

    // Destruyo el mutex del proceso
    mutex_unlock_or_error(&(proceso->mtx_proceso));
    pthread_mutex_destroy(&(proceso->mtx_proceso));

    // Libero el proceso en si
    free(proceso);
}

/**
 * Libera la memoria principal y destruye todas las tablas.
 * Las tablas padres destruyen a sus hijas por lo que la tabla inicial no es liberada, eso debe hacerse despues de llamar este metodo en la destruccion del proceso
 */
void destruir_tablas_y_liberar(t_tabla_paginas * tabla_actual, uint32_t nivel_tabla, t_liberador liberador) {
    // Si la tabla no tiene elementos, retorno directamente
    if (tabla_actual->elementos == NULL) {
        return;
    }
    if (nivel_tabla == memconfig.cantidad_niveles) {
        // Primero libero los frames de la memoria principal o del swap (se encarga el liberador)
        uint32_t i = 0;
        uint32_t ** paginas = (uint32_t **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && paginas[i] != NULL) {
            liberador(*paginas[i]);
            free(paginas[i]);
            i++;
        }

        // Por ultimo, libero la estructura de punteros de las paginas
        free(tabla_actual->elementos);
    } else {
        // Llamo para que las tablas hijas liberen a sus hijas y luego libero las mismas
        uint32_t i = 0;
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && tablas_hijas[i] != NULL) {
            destruir_tablas_y_liberar(tablas_hijas[i], nivel_tabla + 1, liberador);
            free(tablas_hijas[i]);
            i++;
        }

        // Por ultimo, libero la estructura de punteros de las tablas
        free(tabla_actual->elementos);
    }
}

void liberar_proceso_memoria(t_proceso * proceso) {
    // Libero los frames del bitmap y el las tablas de niveles inferiores
    destruir_tablas_y_liberar(proceso->tabla_inicial, (uint32_t)1U, liberar_frame);

    // Vuelvo a poner los frames como disponibles
    disponibilizar_frames(proceso->cantidad_paginas);
}

/*
  __  __ ______ __  __  ____  _______     __  _____  _    _ __  __ _____
 |  \/  |  ____|  \/  |/ __ \|  __ \ \   / / |  __ \| |  | |  \/  |  __ \
 | \  / | |__  | \  / | |  | | |__) \ \_/ /  | |  | | |  | | \  / | |__) |
 | |\/| |  __| | |\/| | |  | |  _  / \   /   | |  | | |  | | |\/| |  ___/
 | |  | | |____| |  | | |__| | | \ \  | |    | |__| | |__| | |  | | |
 |_|  |_|______|_|  |_|\____/|_|  \_\ |_|    |_____/ \____/|_|  |_|_|

*/

uint8_t hacer_memory_dump_proceso(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    if (pid == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para el pid del proceso. PID %u", pid_original);
    }
    mutex_lock_or_error(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    mutex_unlock_or_error(&mtx_diccionario_procesos);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento hacer memory dump de un proceso que no se creo. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    if (pthread_mutex_lock(&(proceso->mtx_proceso)) != 0) {
        log_error(logger, "[MEMORIA] - Ocurrio un error al blockear el mutex de un proceso. PID %u", pid_original);
        return MEMORY_FAILURE;
    }

    // Obtengo la timestamp y creo el nombre del archivo
    char * timestamp = obtener_timestamp();
    if (timestamp == NULL) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para la timestamp del dump. PID %u", pid_original);
    }
    char * nombre_archivo = malloc(4 + strlen(pid) + 2 + strlen(timestamp) + 4 + 1);
    if (nombre_archivo == NULL) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - No hay suficiente memoria para asignar el nombre del archivo de dump. PID %u", pid_original);
    }
    *nombre_archivo = '\0';
    strncat(nombre_archivo, "PID(", 5);
    strncat(nombre_archivo, pid, strlen(pid));
    strncat(nombre_archivo, ") ", 3);
    strncat(nombre_archivo, timestamp, strlen(timestamp));
    strncat(nombre_archivo, ".dmp", 5);

    // Se crea la ruta completa del archivo de dump
    char * ruta_archivo = malloc(strlen(memconfig.direccion_carpeta_dump) + strlen(nombre_archivo) + 1);
    if (ruta_archivo == NULL) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - No hay suficiente memoria para asignar la ruta del archivo de dump. PID %u", pid_original);
    }
    *ruta_archivo = '\0';
    strncat(ruta_archivo, memconfig.direccion_carpeta_dump, strlen(memconfig.direccion_carpeta_dump));
    strncat(ruta_archivo, nombre_archivo, strlen(nombre_archivo));

    // Se crea el archivo donde se va a hacer el dump
    FILE * archivo = fopen(ruta_archivo, "w");
    if (archivo == NULL) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - Error al crear el archivo de dump para el proceso. PID: %u", pid_original);
    }

    t_operacion_tabla_argumentos * operacion = (t_operacion_tabla_argumentos *)malloc(sizeof(t_operacion_tabla_argumentos));
    if (operacion == NULL) {
        mutex_unlock_or_error(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - No hay suficiente memoria para la estructura de la operacion para hacer dump. PID %u", pid_original);
    }
    operacion->op = hacer_dump;
    operacion->argumentos = (void *)archivo;

    // Se recorren las tablas, haciendo el dump en orden de las paginas
    recorrer_tablas_y_realizar_operacion(proceso->tabla_inicial, (uint32_t)1U, operacion);

    // Se cierra el archivo y liberan las variables
    fclose(archivo);
    free(operacion);
    free(pid);
    free(timestamp);
    free(nombre_archivo);
    free(ruta_archivo);

    mutex_unlock_or_error(&(proceso->mtx_proceso));

    espero_retardo_memoria();

    return MEMORY_SUCCESS;
}

void hacer_dump(void * archivo_void, uint32_t * pagina) {
    FILE * archivo = (FILE *)archivo_void;
    char * dump = mem_hexstring(calcular_puntero_con_frame(*pagina), memconfig.tamanio_pagina);
    fprintf(archivo, "%s\n", dump);
    free(dump);
}

/*
 /$$   /$$ /$$$$$$$$ /$$$$$$ /$$        /$$$$$$
| $$  | $$|__  $$__/|_  $$_/| $$       /$$__  $$
| $$  | $$   | $$     | $$  | $$      | $$  \__/
| $$  | $$   | $$     | $$  | $$      |  $$$$$$
| $$  | $$   | $$     | $$  | $$       \____  $$
| $$  | $$   | $$     | $$  | $$       /$$  \ $$
|  $$$$$$/   | $$    /$$$$$$| $$$$$$$$|  $$$$$$/
 \______/    |__/   |______/|________/ \______/
*/

/**
 * Se espera que se reciba una estructura con una operacion para que se aplique a cada pagina de la tabla,
 * el struct permite una "aplicacion parcial" de la operacion a realizar
 */
void recorrer_tablas_y_realizar_operacion(t_tabla_paginas * tabla_actual, uint32_t nivel_tabla, t_operacion_tabla_argumentos * operacion) {
    // Si la tabla no tiene elementos retorno directamente
    if (tabla_actual->elementos == NULL) {
        return;
    }
    if (nivel_tabla == memconfig.cantidad_niveles) {
        uint32_t i = 0U;
        uint32_t ** paginas = (uint32_t **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && paginas[i] != NULL) {
            // Realizo la operación en cada pagina
            operacion->op(operacion->argumentos, paginas[i]);
            i++;
        }
    } else {
        // Se recorren recursivamente las tablas hijas
        uint32_t i = 0;
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && tablas_hijas[i] != NULL) {
            recorrer_tablas_y_realizar_operacion(tablas_hijas[i], nivel_tabla + 1, operacion);
            i++;
        }
    }
}

// Devuelve el puntero al inicio de un frame especifico
void * calcular_puntero_con_frame(uint32_t frame) {
    return memoria_principal + (memconfig.tamanio_pagina * frame);
}

bool reservar_frames(uint32_t paginas) {
    // Se fija si puede asignar los frames, los reserva si es posible
    mutex_lock_or_error(&mtx_reserva_frames);
    if (frames_disponibles < paginas) {
        mutex_unlock_or_error(&mtx_reserva_frames);
        return false;
    }
    frames_disponibles -= paginas;
    mutex_unlock_or_error(&mtx_reserva_frames);
    return true;
}

void disponibilizar_frames(uint32_t paginas) {
    mutex_lock_or_error(&mtx_reserva_frames);
    frames_disponibles += paginas;
    mutex_unlock_or_error(&mtx_reserva_frames);
}

uint32_t asignar_frame() {
    uint32_t i = 0;
    mutex_lock_or_error(&mtx_bitmap_frames);

    // Busco un frame libre
    while (bitarray_test_bit(bitmap_frames, i) && i < frames_totales) {
        i++;
    }

    // Si no lo encuentro, aborto ya que deberia estar reservado
    if (i == frames_totales) {
        mutex_unlock_or_error(&mtx_bitmap_frames);
        log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar la pagina a un frame, se alcanzo el fin del bitmap");
    }

    // Si lo encuentro cambio el bit en el bitmap
    bitarray_set_bit(bitmap_frames, i);
    mutex_unlock_or_error(&mtx_bitmap_frames);
    return i;
}

void liberar_frame(uint32_t i) {
    mutex_lock_or_error(&mtx_bitmap_frames);
    bitarray_clean_bit(bitmap_frames, i);
    mutex_unlock_or_error(&mtx_bitmap_frames);
}

void espero_retardo_memoria() {
    usleep(memconfig.retardo_memoria * 1000);
}