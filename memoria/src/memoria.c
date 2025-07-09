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

#define LINEA_MAXIMA 1024

void * memoria_principal;

pthread_mutex_t mtx_bitmap_frames;
t_bitarray * bitmap_frames; // Tiene el estado de los frames: 0 esta libre, 1 esta en uso

int frames_totales;

pthread_mutex_t mtx_asignacion_frames;
int frames_disponibles;

t_memconfig memconfig; // Tiene la configuracion de la memoria

pthread_mutex_t mtx_diccionario_procesos;
t_dictionary * procesos; // procesos[pid]

pthread_mutex_t mtx_bitmap_swap;
t_bitarray * bitmap_swap; // Tiene el estado del swap: 0 esta libre, 1 esta en uso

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

    es_puerto_valido(memconfig.puerto_memoria);

    crear_archivo_si_no_existe(memconfig.direccion_archivo_swap);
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
    } else if (memconfig.tamanio_memoria % memconfig.tamanio_pagina != 0) {
        log_error_and_abort(logger, "[MEMORIA] - El tamanio de memoria debe ser divisible por el tamanio de pagina");
        return;
    }

    procesos = dictionary_create();
    frames_totales = memconfig.tamanio_memoria / memconfig.tamanio_pagina;
    frames_disponibles = frames_totales;

    size_t tamanio_bitarray = round_up_division((uint32_t)memconfig.tamanio_memoria, (uint32_t)8);
    char * bitarray = calloc(tamanio_bitarray, 1);

    if (bitarray == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear el bitmap de frames");
        return;
    }

    bitmap_frames = bitarray_create_with_mode(bitarray, tamanio_bitarray, LSB_FIRST);

    pthread_mutex_init(&mtx_asignacion_frames, NULL);
    pthread_mutex_init(&mtx_bitmap_frames, NULL);
    pthread_mutex_init(&mtx_diccionario_procesos, NULL);
}

void inicializar_swap() {
    size_t tamanio_bitarray = round_up_division((uint32_t)memconfig.tamanio_memoria, (uint32_t)8);
    char * bitarray = calloc(tamanio_bitarray, 1);

    if (bitarray == NULL) {
        log_error_and_abort(logger, "[SWAP] - No hay memoria suficiente para crear el bitmap de swap");
        return;
    }

    bitmap_swap = bitarray_create_with_mode(bitarray, tamanio_bitarray, LSB_FIRST);

    pthread_mutex_init(&mtx_bitmap_swap, NULL);
}

void finalizar_memoria() {
    dictionary_destroy_and_destroy_elements(procesos, free);
    bitarray_destroy(bitmap_frames);
    free(memoria_principal);
}

char * lectura_memoria_usuario(uint32_t frame, uint32_t offset, uint32_t longitud_contenido) {
    char * memoria_a_leer = ((char *)calcular_puntero_con_frame(frame)) + offset;
    char * aux = malloc(longitud_contenido + 1);
    *aux = '\0';
    strncat(aux, memoria_a_leer, longitud_contenido);

    espero_retardo_memoria();

    return aux;
}

void escritura_memoria_usuario(uint32_t frame, uint32_t offset, char * contenido, uint32_t longitud_contenido) {
    char * memoria_a_escribir = ((char *)calcular_puntero_con_frame(frame)) + offset;

    strncpy(memoria_a_escribir, contenido, longitud_contenido);

    espero_retardo_memoria();
}

uint32_t recuperar_frame(uint32_t pid_original, int entradas_tablas[]) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    free(pid);

    // Voy accediendo a las tablas de paginas (todas menos la ultima que tiene los frames)
    t_tabla_paginas * tabla_actual = proceso->tabla_inicial;
    int i = 0;
    while (i < memconfig.cantidad_niveles - 1) {
        espero_retardo_memoria();
        proceso->metricas->accesos_tablas++;
        if (tabla_actual->elementos == NULL) {
            log_error_and_abort(logger, "[MEMORIA] - Se intento acceder a una tabla de paginas sin entradas");
            return -1;
        }
        tabla_actual = *(((t_tabla_paginas **)(tabla_actual->elementos)) + entradas_tablas[i]);
        i++;
    }
    int ** paginas = (int **)(tabla_actual->elementos);
    return *paginas[entradas_tablas[i]];
}

// No se libera el char * que devuelve, es liberado cuando se destruye el proceso
char * recuperar_instruccion(uint32_t pid_original, uint32_t pc) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);

    if (proceso->cantidad_instrucciones >= pc) {
        log_error_and_abort(logger, "[MEMORIA] - El PC es mayor a las instrucciones disponibles del proceso %d, PC: %d", pid_original, pc);
        return NULL;
    }
    espero_retardo_memoria();
    return proceso->instrucciones[pc];
}

void liberar_proceso(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);

    // Libero los frames del bitmap y el las tablas de niveles inferiores
    destruir_tablas_y_liberar_frames(proceso->tabla_inicial, 1);

    // Vuelvo a poner los frames como disponibles
    pthread_mutex_lock(&mtx_asignacion_frames);
    frames_disponibles += proceso->cantidad_paginas;
    pthread_mutex_unlock(&mtx_asignacion_frames);

    // Libero la tabla inicial
    free(proceso->tabla_inicial);

    // Logueo las metricas
    log_info(logger, "## PID: %d - Proceso Destruido - Métricas - Acc.T.Pag: %d; Inst.Sol.: %d; SWAP: %d; Mem.Prin.: %d; Lec.Mem.: %d; Esc.Mem.: %d", pid_original, proceso->metricas->accesos_tablas, proceso->metricas->instrucciones_solicitadas, proceso->metricas->bajadas_swap, proceso->metricas->subidas_memoria, proceso->metricas->lecturas_memoria, proceso->metricas->escrituras_memoria);

    // Libero la memoria de las metricas
    free(proceso->metricas);

    // Libero la memoria de las instrucciones
    for (int i = 0; i < proceso->cantidad_instrucciones; i++) {
        free(proceso->instrucciones[i]);
    }
    free(proceso->instrucciones);

    // Remuevo el proceso del diccionario
    pthread_mutex_lock(&mtx_diccionario_procesos);
    dictionary_remove(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);

    // Libero el proceso en si
    free(proceso);
    free(pid);

    espero_retardo_memoria();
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
    strncat(nombre_archivo, pid, strlen(pid) + 1);
    strncat(nombre_archivo, "-", 2);
    strncat(nombre_archivo, timestamp, strlen(timestamp) + 1);
    strncat(nombre_archivo, ".dmp", 5);

    // Se crea la ruta completa del archivo de dump
    char * ruta_archivo = malloc(strlen(memconfig.direccion_carpeta_dump) + strlen(nombre_archivo) + 1);
    *ruta_archivo = '\0';
    strncat(ruta_archivo, memconfig.direccion_carpeta_dump, strlen(memconfig.direccion_carpeta_dump) + 1);
    strncat(ruta_archivo, nombre_archivo, strlen(nombre_archivo) + 1);

    // Se crea el archivo donde se va a hacer el dump
    FILE * archivo = fopen(ruta_archivo, "w");

    // Se recorren las tablas, haciendo el dump en orden de las paginas
    recorrer_tablas_con_archivo(archivo, proceso->tabla_inicial, 1, MEMORY_DUMP);

    // Se cierra el archivo y liberan las variables
    fclose(archivo);
    free(pid);
    free(timestamp);
    free(nombre_archivo);
    free(ruta_archivo);

    espero_retardo_memoria();
}

// Devuelve 1 si se pudo crear el proceso, 0 si no
uint8_t crear_proceso(uint32_t pid_original, char * codigo, int tamanio) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);

    // Se redondea para arriba el espacio solicitado
    int cantidad_paginas = round_up_division(tamanio, memconfig.tamanio_pagina);

    // Se fija si puede asignar los frames, los reserva si es posible
    pthread_mutex_lock(&mtx_asignacion_frames);
    if (frames_disponibles < cantidad_paginas) {
        pthread_mutex_unlock(&mtx_asignacion_frames);
        return 0;
    }
    frames_disponibles -= cantidad_paginas;
    pthread_mutex_unlock(&mtx_asignacion_frames);

    // Crea la estructura principal del proceso
    t_proceso * proceso = (t_proceso *)malloc(sizeof(t_proceso));
    if (proceso == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear la estructura principal del proceso %u", pid_original);
        return 0;
    }

    // Guardo la cantidad de paginas
    proceso->cantidad_paginas = cantidad_paginas;

    // Creo la estructura para guardar las metricas y las inicializo todas
    proceso->metricas = (t_metricas *)malloc(sizeof(t_metricas));
    if (proceso->metricas == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear la estructura de metricas del proceso %u", pid_original);
        return 0;
    }
    inicializar_metricas(proceso->metricas);

    // Leo y guardo las instrucciones
    char * path = malloc(strlen(codigo) + strlen(memconfig.direccion_carpeta_instrucciones) + 1);
    *path = '\0';
    strncat(path, memconfig.direccion_carpeta_instrucciones, strlen(memconfig.direccion_carpeta_instrucciones) + 1);
    strncat(path, codigo, strlen(codigo) + 1);
    proceso->instrucciones = leer_instrucciones(path, &(proceso->cantidad_instrucciones));
    free(path);

    // Creo las tablas de paginas y asigno los frames de la memoria principar
    proceso->tabla_inicial = (t_tabla_paginas *)malloc(sizeof(t_tabla_paginas));
    if (proceso->tabla_inicial == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No hay memoria suficiente para crear la tabla inicial del proceso %u", pid_original);
        return 0;
    }
    if (crear_tablas_y_asignar_frames(proceso->tabla_inicial, cantidad_paginas, 1)) {
        log_error_and_abort(logger, "[MEMORIA] - Hubo un problema al asignar frames al proceso %u", pid_original);
        return 0;
    }

    // Flag de que el proceso tiene asignado frames en la memoria principal
    proceso->esta_en_memoria = 1;

    // Agrego el proceso al diccionario de procesos
    pthread_mutex_lock(&mtx_diccionario_procesos);
    dictionary_put(procesos, pid, proceso);
    pthread_mutex_unlock(&mtx_diccionario_procesos);

    espero_retardo_memoria();

    free(pid);
    return 1;
}

char ** leer_instrucciones(char * path, int * cantidad_instrucciones) {
    FILE * file = fopen(path, "r");
    if (file == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - No se pudo abrir el archivo de codigo");
        return NULL;
    }

    int lineas = 1; // Se inicia en 1 para tener en cuenta la linea final que no debe tener un salto de linea
    char c;
    // Cuento la cantidad de lineas para saber la cantidad de instrucciones
    for (c = getc(file); c != EOF; c = getc(file)) {
        if (c == '\n') {
            lineas = lineas + 1;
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
    int i = 0;
    while (fgets(buffer, LINEA_MAXIMA, file)) {
        int longitud = strcspn(buffer, "\n");

        // Se asigna solo el espacio que se necesita, se le agrega 1 para agregar \0
        char * instruccion = (char *)malloc((longitud + 1));
        *instruccion = '\0';
        strncat(instruccion, buffer, longitud + 1);

        // Se agrega la instruccion a las instrucciones del proceso
        instrucciones[i] = instruccion;
    }
    fclose(file);

    return instrucciones;
}

void inicializar_metricas(t_metricas * metricas) {
    metricas->accesos_tablas = 0;
    metricas->instrucciones_solicitadas = 0;
    metricas->bajadas_swap = 0;
    metricas->subidas_memoria = 1; // Como cuando se crea un proceso se sube a memoria, se inicializa en 1 la metrica
    metricas->lecturas_memoria = 0;
    metricas->escrituras_memoria = 0;
}

/**
 * El nivel de la tabla inicial es 1. Devuelve las paginas sin asignar restantes, por lo que al final siempre deberia devolver 0
 * Solo se crean las tablas necesarias.
 */
int crear_tablas_y_asignar_frames(t_tabla_paginas * tabla_actual, int cantidad_paginas, int nivel_tabla) {
    if (nivel_tabla == memconfig.cantidad_niveles) {
        // Reservo memoria para los punteros a los frames
        tabla_actual->elementos = (void **)calloc(memconfig.entradas_por_tabla, sizeof(int *));
        if (tabla_actual->elementos == NULL) {
            log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar memoria para los punteros de las paginas");
            return 1;
        }
        int ** paginas = (int **)tabla_actual->elementos;

        // Asigno cada pagina a un frame tantas veces como entradas pueda tener la tabla o hasta que se asignen todas las paginas
        int i = 0;
        while (cantidad_paginas && i < memconfig.entradas_por_tabla) {
            int * pagina = paginas[i];
            pagina = malloc(sizeof(int));
            int frame = asignar_frame();
            if (frame == -1) {
                log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar frames para las paginas");
                return 1;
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
            return 1;
        }
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;

        // Creo recursivamente las tablas hijas tantas como entradas pueda tener la tabla o hasta que no haya mas paginas para asignar
        int i = 0;
        while (cantidad_paginas && i < memconfig.entradas_por_tabla) {
            t_tabla_paginas * tabla_hija = tablas_hijas[i];
            tabla_hija = malloc(sizeof(t_tabla_paginas));
            if (tabla_hija == NULL) {
                log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar memoria para las tablas de paginas");
                return 1;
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
void destruir_tablas_y_liberar_frames(t_tabla_paginas * tabla_actual, int nivel_tabla) {
    // Si la tabla no tiene elementos, retorno directamente
    if (tabla_actual->elementos == NULL) {
        return;
    }
    if (nivel_tabla == memconfig.cantidad_niveles) {
        // Primero libero los frames de la memoria principal
        int i = 0;
        int ** paginas = (int **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla && paginas[i] != NULL) {
            liberar_frame(*paginas[i]);
            free(paginas[i]);
            i++;
        }

        // Por ultimo, libero la estructura de punteros de las paginas
        free(tabla_actual->elementos);
    } else {
        // Llamo para que las tablas hijas liberen a sus hijas y luego libero las mismas
        int i = 0;
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla) {
            destruir_tablas_y_liberar_frames(tablas_hijas[i], nivel_tabla + 1);
            free(tablas_hijas[i]);
            i++;
        }

        // Por ultimo, libero la estructura de punteros de las tablas
        free(tabla_actual->elementos);
    }
}

// Devuelve el puntero al inicio de un frame especifico
void * calcular_puntero_con_frame(int frame) {
    return memoria_principal + (memconfig.tamanio_pagina * frame);
}

// Devuelve el numero de frame correspondiente a un puntero del inicio de un frame
int calcular_frame_con_puntero(void * puntero) {
    if ((puntero - memoria_principal) % memconfig.tamanio_pagina) {
        log_error_and_abort(logger, "[MEMORIA] - No se pudo calcular el frame correspondiente al puntero");
        return -1;
    }
    return (puntero - memoria_principal) / memconfig.tamanio_pagina;
}

int asignar_frame() {
    int i = 0;
    pthread_mutex_lock(&mtx_bitmap_frames);

    // Busco un frame libre
    while (bitarray_test_bit(bitmap_frames, i) && i < frames_totales) {
        i++;
    }

    // Si no lo encuentro, aborto
    if (i == frames_totales) {
        pthread_mutex_unlock(&mtx_bitmap_frames);
        log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar la pagina a un frame");
        return -1;
    }

    // Si lo encuentro cambio el bit en el bitmap
    bitarray_set_bit(bitmap_frames, i);
    pthread_mutex_unlock(&mtx_bitmap_frames);
    return i;
}

void liberar_frame(int i) {
    pthread_mutex_lock(&mtx_bitmap_frames);
    bitarray_clean_bit(bitmap_frames, i);
    pthread_mutex_unlock(&mtx_bitmap_frames);
}

void espero_retardo_memoria() {
    usleep(memconfig.retardo_memoria * 1000);
}

void espero_retardo_swap() {
    usleep(memconfig.retardo_swap * 1000);
}

void hacer_suspencion_proceso(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    free(pid);

    if (proceso->esta_en_memoria == 0) {
        return;
    }

    proceso->esta_en_memoria = 0;
    proceso->metricas->bajadas_swap++;

    // TODO: Revisar metricas
    // TODO: Meter lock de archivo

    FILE * archivo = txt_open_for_append(memconfig.direccion_archivo_swap);

    // Se recorren las tablas, haciendo la escritura en swap
    recorrer_tablas_con_archivo(archivo, proceso->tabla_inicial, 1, ESCRITURA_SWAP);

    txt_close_file(archivo);

    pthread_mutex_lock(&mtx_asignacion_frames);
    frames_disponibles += proceso->cantidad_paginas;
    pthread_mutex_unlock(&mtx_asignacion_frames);

    espero_retardo_memoria();
    espero_retardo_swap();
}

void hacer_dessuspencion_proceso(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    free(pid);

    if (proceso->esta_en_memoria == 1) {
        return;
    }

    pthread_mutex_lock(&mtx_asignacion_frames);
    if (frames_disponibles < proceso->cantidad_paginas) {
        pthread_mutex_unlock(&mtx_asignacion_frames);
        return;
    }
    frames_disponibles -= proceso->cantidad_paginas;
    pthread_mutex_unlock(&mtx_asignacion_frames);

    proceso->esta_en_memoria = 1;

    // TODO: Revisar metricas

    FILE * archivo = fopen(memconfig.direccion_archivo_swap, "r");
    // Se recorren las tablas, haciendo la lectura en swap
    recorrer_tablas_con_archivo(archivo, proceso->tabla_inicial, 1, LECTURA_SWAP);

    txt_close_file(archivo);

    espero_retardo_memoria();
    espero_retardo_swap();
}

/*
    Recorre las tablas de la memoria y realiza una operación sobre un archivo.
*/
void recorrer_tablas_con_archivo(FILE * archivo, t_tabla_paginas * tabla_actual, int nivel_tabla, enum archivo_operacion codigo) {
    // Si la tabla no tiene elementos retorno directamente
    if (tabla_actual->elementos == NULL) {
        return;
    }
    if (nivel_tabla == memconfig.cantidad_niveles) {
        // Se escribe todo lo que hay en la pagina en el archivo
        int i = 0;
        int ** paginas = (int **)tabla_actual->elementos;
        uint32_t offset = 0;
        void * puntero_pagina;
        while (i < memconfig.entradas_por_tabla) {
            switch (codigo) {
            case ESCRITURA_SWAP:
                puntero_pagina = calcular_puntero_con_frame(*paginas[i]);

                int bloque_swap = asignar_bloque_swap();
                if (bloque_swap == -1) {
                    log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar un bloques de swap para las paginas");
                    return;
                }

                // Libero frame
                liberar_frame(*paginas[i]);

                // Cargo bloque swap
                offset = bloque_swap * memconfig.tamanio_pagina;
                *paginas[i] = bloque_swap;
                fseek(archivo, offset, SEEK_SET);
                fwrite(puntero_pagina, 1, memconfig.tamanio_pagina, archivo);

                break;
            case LECTURA_SWAP:
                offset = *paginas[i] * memconfig.tamanio_pagina;

                int frame = asignar_frame();
                if (frame == -1) {
                    log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar frames para las paginas");
                    return;
                }

                puntero_pagina = calcular_puntero_con_frame(frame);

                // Libero bloque swap
                liberar_bloque_swap(*paginas[i]);

                // Cargo frame
                fseek(archivo, offset, SEEK_SET);
                fread(puntero_pagina, memconfig.tamanio_pagina, 1, archivo);
                *paginas[i] = frame;

                break;
            case MEMORY_DUMP:
                fprintf(archivo, "%s", (char *)calcular_puntero_con_frame(*paginas[i])); // TODO Chequear si esto imprime todo lo que tenga en memoria el void*

                break;
            default:
                log_error_and_abort(logger, "[MEMORIA] - Codigo de operacion desconocido %u", codigo);
                break;
            }

            i++;
        }
    } else {
        // Se recorren recursivamente las tablas hijas
        int i = 0;
        t_tabla_paginas ** tablas_hijas = (t_tabla_paginas **)tabla_actual->elementos;
        while (i < memconfig.entradas_por_tabla) {
            recorrer_tablas_con_archivo(archivo, tablas_hijas[i], nivel_tabla + 1, codigo);
            i++;
        }
    }
}

int asignar_bloque_swap() {
    int i = 0;
    pthread_mutex_lock(&mtx_bitmap_swap);

    // Busco un frame libre
    while (bitarray_test_bit(bitmap_swap, i) && i < frames_totales) {
        i++;
    }

    // Si no lo encuentro, aborto
    if (i == frames_totales) {
        pthread_mutex_unlock(&mtx_bitmap_swap);
        log_error_and_abort(logger, "[MEMORIA] - No se pudo asignar la pagina a un bloque de swap");
        return -1;
    }

    // Si lo encuentro cambio el bit en el bitmap
    bitarray_set_bit(bitmap_swap, i);
    pthread_mutex_unlock(&mtx_bitmap_swap);
    return i;
}

void liberar_bloque_swap(int i) {
    pthread_mutex_lock(&mtx_bitmap_swap);
    bitarray_clean_bit(bitmap_swap, i);
    pthread_mutex_unlock(&mtx_bitmap_swap);
}