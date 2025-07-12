#include <memoria.h>

#define KEY_PUERTO_ESCUCHA "PUERTO_ESCUCHA"
#define KEY_TAMANIO_MEMORIA "TAM_MEMORIA"
#define KEY_TAMANIO_PAGINA "TAM_PAGINA"
#define KEY_ENTRADAS_POR_TABLA "ENTRADAS_POR_TABLA"
#define KEY_CANTIDAD_NIVELES "CANTIDAD_NIVELES"
#define KEY_RETARDO_MEMORIA "RETARDO_MEMORIA"
#define KEY_PATH_SWAPFILE "PATH_SWAPFILE"
#define KEY_RETARDO_SWAP "RETARDO_SWAP"
#define KEY_LOG_LEVEL "LOG_LEVEL"
#define KEY_PATH_INSTRUCCIONES "PATH_INSTRUCCIONES"
#define KEY_DUMP_PATH "DUMP_PATH"
#define KEY_TAMANIO_SWAP "TAM_SWAP"

#define LINEA_MAXIMA 1024

void * memoria_principal;

pthread_mutex_t mtx_bitmap_frames;
t_bitarray * bitmap_frames; // Tiene el estado de los frames: 0 esta libre, 1 esta en uso

uint32_t frames_totales;

pthread_mutex_t mtx_reserva_frames;
uint32_t frames_disponibles;

t_memconfig memconfig; // Tiene la configuracion de la memoria

pthread_mutex_t mtx_diccionario_procesos;
t_dictionary * procesos; // procesos[pid]

pthread_mutex_t mtx_swapfile;
t_bitarray * bitmap_swap; // Tiene el estado de los espacios para paginas del swap: 0 esta libre, 1 esta en uso
void * mapeo_swap;

uint32_t swap_paginas_totales;

pthread_mutex_t mtx_reserva_swap;
uint32_t swap_paginas_disponibles;

bool verificar_configuracion(char * key) {
    bool tiene_configuracion = config_has_property(config, key);

    if (!tiene_configuracion) {
        log_error_and_abort(logger, "[MEMORIA] - La configuracion [%s] es requerida", key);
    }

    return tiene_configuracion;
}

bool es_puerto_valido(int port) {
    return port >= 1024 && port <= 65535;
}

void inicializar_configuracion() {
    if (config == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - La configuracion de la memoria es requerida");
        return;
    }

    verificar_configuracion(KEY_PUERTO_ESCUCHA);
    verificar_configuracion(KEY_TAMANIO_MEMORIA);
    verificar_configuracion(KEY_TAMANIO_PAGINA);
    verificar_configuracion(KEY_ENTRADAS_POR_TABLA);
    verificar_configuracion(KEY_CANTIDAD_NIVELES);
    verificar_configuracion(KEY_RETARDO_MEMORIA);
    verificar_configuracion(KEY_PATH_SWAPFILE);
    verificar_configuracion(KEY_RETARDO_SWAP);
    verificar_configuracion(KEY_LOG_LEVEL);
    verificar_configuracion(KEY_DUMP_PATH);
    verificar_configuracion(KEY_PATH_INSTRUCCIONES);
    verificar_configuracion(KEY_TAMANIO_SWAP);

    memconfig.puerto_memoria = config_get_int_value(config, KEY_PUERTO_ESCUCHA);
    memconfig.tamanio_memoria = config_get_int_value(config, KEY_TAMANIO_MEMORIA);
    memconfig.tamanio_pagina = config_get_int_value(config, KEY_TAMANIO_PAGINA);
    memconfig.entradas_por_tabla = config_get_int_value(config, KEY_ENTRADAS_POR_TABLA);
    memconfig.cantidad_niveles = config_get_int_value(config, KEY_CANTIDAD_NIVELES);
    memconfig.retardo_memoria = config_get_int_value(config, KEY_RETARDO_MEMORIA);
    memconfig.direccion_archivo_swap = config_get_string_value(config, KEY_PATH_SWAPFILE);
    memconfig.retardo_swap = config_get_int_value(config, KEY_RETARDO_SWAP);
    memconfig.log_level = config_get_string_value(config, KEY_LOG_LEVEL);
    memconfig.direccion_carpeta_dump = config_get_string_value(config, KEY_DUMP_PATH);
    memconfig.direccion_carpeta_instrucciones = config_get_string_value(config, KEY_PATH_INSTRUCCIONES);
    memconfig.tamanio_swap = config_get_int_value(config, KEY_TAMANIO_SWAP);

    es_puerto_valido(memconfig.puerto_memoria);

    crear_directorio_si_no_existe(memconfig.direccion_carpeta_dump);
    crear_directorio_si_no_existe(memconfig.direccion_carpeta_instrucciones);
}

void inicializar_memoria() {
    memoria_principal = malloc(memconfig.tamanio_memoria);

    if (memoria_principal == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No se logro reservar la memoria principal");
        return;
    }

    if (memconfig.tamanio_pagina == 0) {
        log_error_and_abort(logger, "[MEMORIA] - El tamanio de la pagina debe ser mayor a 0");
        return;
    }
    if (memconfig.tamanio_memoria % memconfig.tamanio_pagina != 0) {
        log_error_and_abort(logger, "[MEMORIA] - El tamanio de memoria debe ser divisible por el tamanio de pagina");
        return;
    }

    procesos = dictionary_create();
    frames_totales = memconfig.tamanio_memoria / memconfig.tamanio_pagina;
    frames_disponibles = frames_totales;

    size_t tamanio_bitarray = round_up_division(frames_totales, (uint32_t)8U);
    char * bitarray = calloc(tamanio_bitarray, 1);

    if (bitarray == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear el bitmap de frames");
        return;
    }

    bitmap_frames = bitarray_create_with_mode(bitarray, tamanio_bitarray, LSB_FIRST);

    if (pthread_mutex_init(&mtx_reserva_frames, NULL)) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializar el mutex de reserva de frames");
        return;
    }
    if (pthread_mutex_init(&mtx_bitmap_frames, NULL)) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializar el mutex de bitmap de frames");
        return;
    }
    if (pthread_mutex_init(&mtx_diccionario_procesos, NULL)) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializar el mutex de diccionario de procesos");
        return;
    }
}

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
    if(swap == NULL){
        log_error_and_abort(logger, "[SWAP] - Error al crear el archivo de swap");
        return;
    }
    int fildes = fileno(swap);
    ftruncate(fildes, memconfig.tamanio_swap);
    mapeo_swap = mmap(NULL, memconfig.tamanio_swap, PROT_WRITE | PROT_READ, MAP_SHARED, fildes, 0);
    if(mapeo_swap == MAP_FAILED){
        log_error_and_abort(logger, "[SWAP] - Error al crear el mapeo del swap");
        return;
    }
    fclose(swap);

    if (pthread_mutex_init(&mtx_swapfile, NULL)) {
        log_error_and_abort(logger, "[SWAP] - Error al inicializar el mutex de swapfile");
        return;
    }
    if (pthread_mutex_init(&mtx_reserva_swap, NULL)) {
        log_error_and_abort(logger, "[SWAP] - Error al inicializar el mutex de reserva de swapfile");
        return;
    }
}

void finalizar_memoria() {
    dictionary_destroy_and_destroy_elements(procesos, liberar_estructura_proceso);
    bitarray_destroy(bitmap_frames);
    bitarray_destroy(bitmap_swap);
    pthread_mutex_destroy(&mtx_bitmap_frames);
    pthread_mutex_destroy(&mtx_diccionario_procesos);
    pthread_mutex_destroy(&mtx_reserva_frames);
    pthread_mutex_destroy(&mtx_swapfile);
    pthread_mutex_destroy(&mtx_reserva_swap);
    remove(memconfig.direccion_archivo_swap);
    free(memoria_principal);
    munmap(mapeo_swap, memconfig.tamanio_swap);
}

uint8_t recuperar_proceso_de_swap(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    free(pid);

    // Se fija si puede asignar los frames, los reserva si es posible
    pthread_mutex_lock(&mtx_reserva_frames);
    if (frames_disponibles < proceso->cantidad_paginas) {
        pthread_mutex_unlock(&mtx_reserva_frames);
        log_warning(logger, "[MEMORIA] - No se cuenta con el espacio de memoria necesario para recuperar el proceso desde swap");
        return (uint8_t)0U;
    }
    frames_disponibles -= proceso->cantidad_paginas;
    pthread_mutex_unlock(&mtx_reserva_frames);

    proceso->metricas->subidas_memoria++;

    pthread_mutex_lock(&mtx_swapfile);
    recorrer_tablas_y_recuperar_de_swap(proceso->tabla_inicial, (uint32_t)1U);
    msync(mapeo_swap, memconfig.tamanio_swap, MS_SYNC);
    pthread_mutex_unlock(&mtx_swapfile);

    proceso->esta_en_memoria = 1;

    pthread_mutex_lock(&mtx_reserva_swap);
    swap_paginas_disponibles += proceso->cantidad_paginas;
    pthread_mutex_unlock(&mtx_reserva_swap);

    espero_retardo_memoria();
    espero_retardo_swap();

    return (uint8_t)1U;
}

uint8_t enviar_proceso_a_swap(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    free(pid);

    pthread_mutex_lock(&mtx_reserva_swap);
    if (proceso->cantidad_paginas > swap_paginas_disponibles) {
        pthread_mutex_unlock(&mtx_reserva_swap);
        log_warning(logger, "[SWAP] - No se cuenta con el espacio de swap necesario para recuperar el proceso a swap");
        return (uint8_t)0U;
    }
    swap_paginas_disponibles -= proceso->cantidad_paginas;
    pthread_mutex_unlock(&mtx_reserva_swap);

    proceso->metricas->bajadas_swap++;

    pthread_mutex_lock(&mtx_swapfile);
    recorrer_tablas_y_llevar_a_swap(proceso->tabla_inicial, (uint32_t)1);
    msync(mapeo_swap, memconfig.tamanio_swap, MS_SYNC);
    pthread_mutex_unlock(&mtx_swapfile);

    pthread_mutex_lock(&mtx_reserva_frames);
    frames_disponibles += proceso->cantidad_paginas;
    pthread_mutex_unlock(&mtx_reserva_frames);

    proceso->esta_en_memoria = 0;

    espero_retardo_memoria();
    espero_retardo_swap();

    return (uint8_t)1U;
}

char * lectura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, uint32_t longitud_contenido) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    free(pid);

    proceso->metricas->lecturas_memoria++;

    char * memoria_a_leer = ((char *)calcular_puntero_con_frame(frame)) + offset;
    char * aux = malloc(longitud_contenido + 1);
    *aux = '\0';
    strncat(aux, memoria_a_leer, longitud_contenido);

    espero_retardo_memoria();

    return aux;
}

void escritura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, char * contenido, uint32_t longitud_contenido) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    free(pid);

    proceso->metricas->escrituras_memoria++;

    char * memoria_a_escribir = ((char *)calcular_puntero_con_frame(frame)) + offset;

    strncpy(memoria_a_escribir, contenido, longitud_contenido);

    espero_retardo_memoria();
}

uint32_t recuperar_frame(uint32_t pid_original, uint32_t entradas_tablas[]) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    free(pid);

    // Voy accediendo a las tablas de paginas (todas menos la ultima que tiene los frames)
    t_tabla_paginas * tabla_actual = proceso->tabla_inicial;
    uint32_t i = 0;
    while (i < memconfig.cantidad_niveles - 1) {
        espero_retardo_memoria();
        proceso->metricas->accesos_tablas++;
        if (tabla_actual->elementos == NULL) {
            log_error_and_abort(logger, "[MEMORIA] - Se intento acceder a una tabla de paginas sin entradas");
            return UINT32_MAX;
        }
        tabla_actual = *(((t_tabla_paginas **)(tabla_actual->elementos)) + entradas_tablas[i]);
        i++;
    }

    // Recupero los frames y retorno el requerido
    uint32_t ** paginas = (uint32_t **)(tabla_actual->elementos);
    return *paginas[entradas_tablas[i]];
}

// No se libera el char * que devuelve, es liberado cuando se destruye el proceso
char * recuperar_instruccion(uint32_t pid_original, uint32_t pc) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);

    if (pc >= proceso->cantidad_instrucciones) {
        log_error_and_abort(logger, "[MEMORIA] - El PC es mayor a las instrucciones disponibles del proceso %u, PC: %u", pid_original, pc);
        return NULL;
    }
    espero_retardo_memoria();
    return proceso->instrucciones[pc];
}

void liberar_proceso(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);

    // Logueo las metricas
    log_info(logger, "## PID: %u - Proceso Destruido - Métricas - Acc.T.Pag: %u; Inst.Sol.: %u; SWAP: %u; Mem.Prin.: %u; Lec.Mem.: %u; Esc.Mem.: %u", pid_original, proceso->metricas->accesos_tablas, proceso->metricas->instrucciones_solicitadas, proceso->metricas->bajadas_swap, proceso->metricas->subidas_memoria, proceso->metricas->lecturas_memoria, proceso->metricas->escrituras_memoria);

    // Remuevo el proceso del diccionario, pasandole la funcion que destruye el proceso
    pthread_mutex_lock(&mtx_diccionario_procesos);
    dictionary_remove_and_destroy(procesos, pid, liberar_estructura_proceso);
    pthread_mutex_unlock(&mtx_diccionario_procesos);

    free(pid);

    espero_retardo_memoria();
}

void liberar_estructura_proceso(void * proceso_void) {
    t_proceso * proceso = (t_proceso *)proceso_void;

    // Libero los frames del bitmap y el las tablas de niveles inferiores
    destruir_tablas_y_liberar_frames(proceso->tabla_inicial, (uint32_t)1U);

    // Vuelvo a poner los frames como disponibles
    pthread_mutex_lock(&mtx_reserva_frames);
    frames_disponibles += proceso->cantidad_paginas;
    pthread_mutex_unlock(&mtx_reserva_frames);

    // Libero la tabla inicial
    free(proceso->tabla_inicial);

    // Libero la memoria de las metricas
    free(proceso->metricas);

    // Libero la memoria de las instrucciones
    for (uint32_t i = 0; i < proceso->cantidad_instrucciones; i++) {
        free(proceso->instrucciones[i]);
    }
    free(proceso->instrucciones);

    // Libero el proceso en si
    free(proceso);
}

void hacer_memory_dump_proceso(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);

    // Obtengo la timestamp y creo el nombre del archivo
    char * timestamp = obtener_timestamp();
    char * nombre_archivo = malloc((strlen(pid) + strlen(timestamp) + 6));
    if (nombre_archivo == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay suficiente memoria para asignar el nombre del archivo");
        return;
    }
    *nombre_archivo = '\0';
    strncat(nombre_archivo, pid, strlen(pid));
    strncat(nombre_archivo, "-", 2);
    strncat(nombre_archivo, timestamp, strlen(timestamp));
    strncat(nombre_archivo, ".dmp", 5);

    // Se crea la ruta completa del archivo de dump
    char * ruta_archivo = malloc(strlen(memconfig.direccion_carpeta_dump) + strlen(nombre_archivo) + 1);
    *ruta_archivo = '\0';
    strncat(ruta_archivo, memconfig.direccion_carpeta_dump, strlen(memconfig.direccion_carpeta_dump));
    strncat(ruta_archivo, nombre_archivo, strlen(nombre_archivo));

    // Se crea el archivo donde se va a hacer el dump
    FILE * archivo = fopen(ruta_archivo, "w");
    if (archivo == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - Error al crear el archivo de dump para el proceso PID: %u", pid_original);
        return;
    }

    // Se recorren las tablas, haciendo el dump en orden de las paginas
    recorrer_tablas_y_hacer_dump(archivo, proceso->tabla_inicial, (uint32_t)1U);

    // Se cierra el archivo y liberan las variables
    fclose(archivo);
    free(pid);
    free(timestamp);
    free(nombre_archivo);
    free(ruta_archivo);

    espero_retardo_memoria();
}

// Devuelve 1 si se pudo crear el proceso, 0 si no
uint8_t crear_proceso(uint32_t pid_original, char * codigo, uint32_t tamanio) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);

    // Se redondea para arriba el espacio solicitado
    uint32_t cantidad_paginas = round_up_division(tamanio, (uint32_t)memconfig.tamanio_pagina);

    // Se fija si puede asignar los frames, los reserva si es posible
    pthread_mutex_lock(&mtx_reserva_frames);
    if (frames_disponibles < cantidad_paginas) {
        pthread_mutex_unlock(&mtx_reserva_frames);
        return (uint8_t)0U;
    }
    frames_disponibles -= cantidad_paginas;
    pthread_mutex_unlock(&mtx_reserva_frames);

    // Crea la estructura principal del proceso
    t_proceso * proceso = (t_proceso *)malloc(sizeof(t_proceso));
    if (proceso == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear la estructura principal del proceso %u", pid_original);
        return (uint8_t)0U;
    }

    // Guardo la cantidad de paginas
    proceso->cantidad_paginas = cantidad_paginas;

    // Creo la estructura para guardar las metricas y las inicializo todas
    proceso->metricas = (t_metricas *)malloc(sizeof(t_metricas));
    if (proceso->metricas == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear la estructura de metricas del proceso %u", pid_original);
        return (uint8_t)0U;
    }
    inicializar_metricas(proceso->metricas);

    // Leo y guardo las instrucciones
    char * path = malloc(strlen(codigo) + strlen(memconfig.direccion_carpeta_instrucciones) + 1);
    *path = '\0';
    strncat(path, memconfig.direccion_carpeta_instrucciones, strlen(memconfig.direccion_carpeta_instrucciones));
    strncat(path, codigo, strlen(codigo));
    proceso->instrucciones = leer_instrucciones(path, &(proceso->cantidad_instrucciones));
    free(path);

    // Creo las tablas de paginas y asigno los frames de la memoria principar
    proceso->tabla_inicial = (t_tabla_paginas *)malloc(sizeof(t_tabla_paginas));
    if (proceso->tabla_inicial == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear la tabla inicial del proceso %u", pid_original);
        return (uint8_t)0U;
    }
    if (crear_tablas_y_asignar_frames(proceso->tabla_inicial, cantidad_paginas, 1)) {
        log_error_and_abort(logger, "[MEMORIA] - Hubo un problema al asignar frames al proceso %u", pid_original);
        return (uint8_t)0U;
    }

    // Flag de que el proceso tiene asignado frames en la memoria principal
    proceso->esta_en_memoria = 1;

    // Agrego el proceso al diccionario de procesos
    pthread_mutex_lock(&mtx_diccionario_procesos);
    dictionary_put(procesos, pid, proceso);
    pthread_mutex_unlock(&mtx_diccionario_procesos);

    espero_retardo_memoria();

    free(pid);
    return (uint8_t)1U;
}

char ** leer_instrucciones(char * path, uint32_t * cantidad_instrucciones) {
    FILE * file = fopen(path, "r");
    if (file == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No se pudo abrir el archivo de codigo");
        return NULL;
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
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para las instrucciones del proceso");
        return NULL;
    }

    // Leo linea por linea el archivo
    char buffer[LINEA_MAXIMA];
    uint32_t i = 0;
    while (fgets(buffer, LINEA_MAXIMA, file)) {
        size_t longitud = strcspn(buffer, "\n");

        // Se asigna solo el espacio que se necesita, se le agrega 1 para agregar \0
        char * instruccion = (char *)malloc((longitud + 1));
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
            return UINT32_MAX;
        }
        uint32_t ** paginas = (uint32_t **)tabla_actual->elementos;

        // Asigno cada pagina a un frame tantas veces como entradas pueda tener la tabla o hasta que se asignen todas las paginas
        uint32_t i = 0;
        while (cantidad_paginas && i < memconfig.entradas_por_tabla) {
            uint32_t * pagina = (uint32_t *)malloc(sizeof(uint32_t));
            paginas[i] = pagina;
            uint32_t frame = asignar_frame();
            if (frame == UINT32_MAX) {
                log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar frames para las paginas");
                return UINT32_MAX;
            }
            *pagina = frame;
            cantidad_paginas--;
            i++;
        }
        return cantidad_paginas;
    } else {
        // Reservo memoria para los punteros del siguiente nivel
        tabla_actual->elementos = (void **)calloc(memconfig.entradas_por_tabla, sizeof(t_tabla_paginas *));
        if (tabla_actual->elementos == NULL) {
            log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar memoria para los punteros de las tablas de paginas");
            return UINT32_MAX;
        }
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;

        // Creo recursivamente las tablas hijas tantas como entradas pueda tener la tabla o hasta que no haya mas paginas para asignar
        int i = 0;
        while (cantidad_paginas && i < memconfig.entradas_por_tabla) {
            t_tabla_paginas * tabla_hija = (t_tabla_paginas *)malloc(sizeof(t_tabla_paginas));
            tablas_hijas[i] = tabla_hija;
            if (tabla_hija == NULL) {
                log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar memoria para las tablas de paginas");
                return UINT32_MAX;
            }
            cantidad_paginas = crear_tablas_y_asignar_frames(tabla_hija, cantidad_paginas, nivel_tabla + 1);
            i++;
        }
        return cantidad_paginas;
    }
}

/**
 * Libera la memoria principal y destruye todas las tablas.
 * Las tablas padres destruyen a sus hijas por lo que la tabla inicial no es liberada, eso debe hacerse despues de llamar este metodo en la destruccion del proceso
 */
void destruir_tablas_y_liberar_frames(t_tabla_paginas * tabla_actual, uint32_t nivel_tabla) {
    // Si la tabla no tiene elementos, retorno directamente
    if (tabla_actual->elementos == NULL) {
        return;
    }
    if (nivel_tabla == memconfig.cantidad_niveles) {
        // Primero libero los frames de la memoria principal
        uint32_t i = 0;
        uint32_t ** paginas = (uint32_t **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && paginas[i] != NULL) {
            liberar_frame(*paginas[i]);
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
            destruir_tablas_y_liberar_frames(tablas_hijas[i], nivel_tabla + 1);
            free(tablas_hijas[i]);
            i++;
        }

        // Por ultimo, libero la estructura de punteros de las tablas
        free(tabla_actual->elementos);
    }
}

// El nivel de la tabla inicial es 1
void recorrer_tablas_y_hacer_dump(FILE * archivo, t_tabla_paginas * tabla_actual, uint32_t nivel_tabla) {
    // Si la tabla no tiene elementos retorno directamente
    if (tabla_actual->elementos == NULL) {
        return;
    }
    if (nivel_tabla == memconfig.cantidad_niveles) {
        // Se hace el dump escribiendo todo lo que hay en la pagina en el archivo
        uint32_t i = 0;
        uint32_t ** paginas = (uint32_t **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && paginas[i] != NULL) {
            char * dump = mem_hexstring(calcular_puntero_con_frame(*paginas[i]), memconfig.tamanio_pagina);
            fprintf(archivo, "%s\n", dump);
            free(dump);
            i++;
        }
    } else {
        // Se recorren recursivamente las tablas hijas
        uint32_t i = 0;
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && tablas_hijas[i] != NULL) {
            recorrer_tablas_y_hacer_dump(archivo, tablas_hijas[i], nivel_tabla + 1);
            i++;
        }
    }
}

// El nivel de la tabla inicial es 1
void recorrer_tablas_y_llevar_a_swap(t_tabla_paginas * tabla_actual, uint32_t nivel_tabla) {
    // Si la tabla no tiene elementos retorno directamente
    if (tabla_actual->elementos == NULL) {
        return;
    }
    if (nivel_tabla == memconfig.cantidad_niveles) {
        // Se guardan todas las paginas en orden en el archivo swap
        uint32_t i = 0U;
        uint32_t ** paginas = (uint32_t **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && paginas[i] != NULL) {
            // Calculo el puntero a la memoria donde esta el frame
            void * frame = calcular_puntero_con_frame(*paginas[i]);

            // Libero el frame del bitmap
            liberar_frame(*paginas[i]);

            // Guardo la ubicacion en swap en la tabla de paginas
            uint32_t offset_swap = asignar_bitmap_swap();
            *paginas[i] = offset_swap;

            memcpy(mapeo_swap + (offset_swap * memconfig.tamanio_pagina), frame, memconfig.tamanio_pagina);
            i++;
        }
    } else {
        // Se recorren recursivamente las tablas hijas
        uint32_t i = 0;
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && tablas_hijas[i] != NULL) {
            recorrer_tablas_y_llevar_a_swap(tablas_hijas[i], nivel_tabla + 1);
            i++;
        }
    }
}

// El nivel de la tabla inicial es 1
void recorrer_tablas_y_recuperar_de_swap(t_tabla_paginas * tabla_actual, uint32_t nivel_tabla) {
    // Si la tabla no tiene elementos retorno directamente
    if (tabla_actual->elementos == NULL) {
        return;
    }
    if (nivel_tabla == memconfig.cantidad_niveles) {
        // Se guardan todas las paginas en orden en el archivo swap
        uint32_t i = 0;
        uint32_t ** paginas = (uint32_t **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && paginas[i] != NULL) {
            uint32_t frame_asignado = asignar_frame();
            void * frame = calcular_puntero_con_frame(frame_asignado);

            memcpy(frame, mapeo_swap + ((*paginas[i]) * memconfig.tamanio_pagina), memconfig.tamanio_pagina);
            liberar_bitmap_swap(*paginas[i]);

            *paginas[i] = frame_asignado;
            i++;
        }
    } else {
        // Se recorren recursivamente las tablas hijas
        uint32_t i = 0;
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && tablas_hijas[i] != NULL) {
            recorrer_tablas_y_recuperar_de_swap(tablas_hijas[i], nivel_tabla + 1);
            i++;
        }
    }
}

// Devuelve el puntero al inicio de un frame especifico
void * calcular_puntero_con_frame(uint32_t frame) {
    return memoria_principal + (memconfig.tamanio_pagina * frame);
}

// Devuelve el numero de frame correspondiente a un puntero del inicio de un frame
uint32_t calcular_frame_con_puntero(void * puntero) {
    if ((puntero - memoria_principal) % memconfig.tamanio_pagina) {
        log_error_and_abort(logger, "[MEMORIA] - No se pudo calcular el frame correspondiente al puntero");
        return UINT32_MAX;
    }
    return (puntero - memoria_principal) / memconfig.tamanio_pagina;
}

uint32_t asignar_frame() {
    uint32_t i = 0;
    pthread_mutex_lock(&mtx_bitmap_frames);

    // Busco un frame libre
    while (bitarray_test_bit(bitmap_frames, i) && i < frames_totales) {
        i++;
    }

    // Si no lo encuentro, aborto
    if (i == frames_totales) {
        pthread_mutex_unlock(&mtx_bitmap_frames);
        log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar la pagina a un frame");
        return UINT32_MAX;
    }

    // Si lo encuentro cambio el bit en el bitmap
    bitarray_set_bit(bitmap_frames, i);
    pthread_mutex_unlock(&mtx_bitmap_frames);
    return i;
}

void liberar_frame(uint32_t i) {
    pthread_mutex_lock(&mtx_bitmap_frames);
    bitarray_clean_bit(bitmap_frames, i);
    pthread_mutex_unlock(&mtx_bitmap_frames);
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

void espero_retardo_memoria() {
    usleep(memconfig.retardo_memoria * 1000);
}

void espero_retardo_swap() {
    usleep(memconfig.retardo_swap * 1000);
}