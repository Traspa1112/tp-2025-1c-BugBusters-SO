#include <memoria.h>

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

    if (pthread_mutex_init(&mtx_reserva_frames, NULL) != 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializar el mutex de reserva de frames");
        return;
    }
    if (pthread_mutex_init(&mtx_bitmap_frames, NULL) != 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializar el mutex de bitmap de frames");
        return;
    }
    if (pthread_mutex_init(&mtx_diccionario_procesos, NULL) != 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializar el mutex de diccionario de procesos");
        return;
    }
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

void * lectura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, uint32_t longitud_contenido) {
    if ((offset + longitud_contenido) > memconfig.tamanio_pagina) {
        log_error(logger, "[MEMORIA] - Se intento leer en espacio de memoria más alla del frame solicitado. PID: %u. Frame: %u. Offset: %u. Tamanio Pagina: %d", pid_original, frame, offset, memconfig.tamanio_pagina);
        pthread_exit(NULL);
    }

    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    pthread_mutex_lock(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento leer el espacio de usuario de un proceso que no se creó. PID %u", pid_original);
        pthread_exit(NULL);
    }

    pthread_mutex_lock(&(proceso->mtx_proceso));

    if (!proceso->esta_en_memoria) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error(logger, "[MEMORIA] - Se leer el espacio de usuario de un proceso que no está en memoria. PID %u", pid_original);
        pthread_exit(NULL);
    }

    proceso->metricas->lecturas_memoria++;

    void * lectura = malloc(longitud_contenido);

    memcpy(lectura, calcular_puntero_con_frame(frame) + offset, longitud_contenido);
    pthread_mutex_unlock(&(proceso->mtx_proceso));

    espero_retardo_memoria();

    return lectura;
}

void escritura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, char * contenido, uint32_t longitud_contenido) {
    if ((offset + longitud_contenido) > memconfig.tamanio_pagina) {
        log_error(logger, "[MEMORIA] - Se intento escribir en espacio de memoria más alla del frame solicitado. PID: %u. Frame: %u. Offset: %u. Tamanio Pagina: %d", pid_original, frame, offset, memconfig.tamanio_pagina);
        pthread_exit(NULL);
    }

    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    pthread_mutex_lock(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento escribir el espacio de usuario de un proceso que no se creó. PID %u", pid_original);
        pthread_exit(NULL);
    }

    pthread_mutex_lock(&(proceso->mtx_proceso));

    if (!proceso->esta_en_memoria) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error(logger, "[MEMORIA] - Se intento escribir el espacio de usuario de un proceso que no esta en memoria. PID: %u", pid_original);
        pthread_exit(NULL);
    }

    proceso->metricas->escrituras_memoria++;

    char * memoria_a_escribir = ((char *)calcular_puntero_con_frame(frame)) + offset;

    memcpy(memoria_a_escribir, contenido, longitud_contenido);

    pthread_mutex_unlock(&(proceso->mtx_proceso));

    espero_retardo_memoria();
}

uint32_t recuperar_frame(uint32_t pid_original, uint32_t entradas_tablas[]) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    pthread_mutex_lock(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento recuperar la direccion fisica de un proceso que no se creo. PID: %u", pid_original);
        pthread_exit(NULL); // TODO: Revisar si es correcto hacer un exit al hilo. Quien llamó esta función intenta evaluar UINT32_MAX como un error
    }

    pthread_mutex_lock(&(proceso->mtx_proceso));

    if (!proceso->esta_en_memoria) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error(logger, "[MEMORIA] - Se intento recuperar la direccion fisica de un proceso que no esta en memoria. PID: %u");
        pthread_exit(NULL); // TODO: Revisar si es correcto hacer un exit al hilo. Quien llamó esta función intenta evaluar UINT32_MAX como un error
    }

    // Voy accediendo a las tablas de paginas (todas menos la ultima que tiene los frames)
    t_tabla_paginas * tabla_actual = proceso->tabla_inicial;
    uint32_t i = 0;
    while (i < memconfig.cantidad_niveles - 1) {
        espero_retardo_memoria();
        proceso->metricas->accesos_tablas++;
        if (tabla_actual->elementos == NULL) {
            pthread_mutex_unlock(&(proceso->mtx_proceso));
            // FIXME: Logear información útil. Qué tabla? Que PID?
            log_error(logger, "[MEMORIA] - Se intento acceder a una tabla de paginas sin entradas");
            pthread_exit(NULL); // TODO: Revisar si es correcto hacer un exit al hilo. Quien llamó esta función intenta evaluar UINT32_MAX como un error
        }
        tabla_actual = *(((t_tabla_paginas **)(tabla_actual->elementos)) + entradas_tablas[i]);
        i++;
    }

    // Recupero los frames y retorno el requerido
    proceso->metricas->accesos_tablas++;
    uint32_t ** paginas = (uint32_t **)(tabla_actual->elementos);

    pthread_mutex_unlock(&(proceso->mtx_proceso));

    return *paginas[entradas_tablas[i]];
}

// No se debe liberar el char * que devuelve, es liberado cuando se destruye el proceso
char * recuperar_instruccion(uint32_t pid_original, uint32_t pc) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    pthread_mutex_lock(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);
    free(pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento recuperar la instruccion de un proceso que no se creo. PID %u", pid_original);
        pthread_exit(NULL);
    }

    pthread_mutex_lock(&(proceso->mtx_proceso));

    if (!proceso->esta_en_memoria) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - Se intento recuperar una instruccion de un proceso que no esta en memoria");
        return NULL;
    }

    proceso->metricas->instrucciones_solicitadas++;

    if (pc >= proceso->cantidad_instrucciones) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - El PC es mayor a las instrucciones disponibles del proceso %u, PC: %u", pid_original, pc);
        return NULL;
    }

    pthread_mutex_unlock(&(proceso->mtx_proceso));

    espero_retardo_memoria();
    return proceso->instrucciones[pc];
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

// Devuelve 1 si se pudo crear el proceso, 0 si no
uint8_t crear_proceso(uint32_t pid_original, char * codigo, uint32_t tamanio) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);

    pthread_mutex_lock(&mtx_diccionario_procesos);
    if (dictionary_has_key(procesos, pid)) {
        pthread_mutex_unlock(&mtx_diccionario_procesos);
        log_error_and_abort(logger, "[MEMORIA] - Se intento crear un proceso que ya se encuentra en memoria %u", pid_original);
        return (uint8_t)0U;
    } else {
        pthread_mutex_unlock(&mtx_diccionario_procesos);
    }

    // Se redondea para arriba el espacio solicitado
    uint32_t cantidad_paginas = round_up_division(tamanio, (uint32_t)memconfig.tamanio_pagina);

    // Se fija si puede asignar los frames, los reserva si es posible
    if (!reservar_frames(cantidad_paginas)) {
        return (uint8_t)0U;
    }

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
    proceso->esta_en_memoria = true;

    if (pthread_mutex_init(&(proceso->mtx_proceso), NULL) != 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializar el mutex del proceso %u", pid_original);
        return (uint8_t)0U;
    }

    // Agrego el proceso al diccionario de procesos
    pthread_mutex_lock(&mtx_diccionario_procesos);
    dictionary_put(procesos, pid, proceso);
    pthread_mutex_unlock(&mtx_diccionario_procesos);

    free(pid);

    espero_retardo_memoria();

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

/*
  ______ _____ _   _          _      _____ ______         _____ _____ ____  _   _   _____  _____   ____   _____ ______  _____  ____
 |  ____|_   _| \ | |   /\   | |    |_   _|___  /   /\   / ____|_   _/ __ \| \ | | |  __ \|  __ \ / __ \ / ____|  ____|/ ____|/ __ \
 | |__    | | |  \| |  /  \  | |      | |    / /   /  \ | |      | || |  | |  \| | | |__) | |__) | |  | | |    | |__  | (___ | |  | |
 |  __|   | | | . ` | / /\ \ | |      | |   / /   / /\ \| |      | || |  | | . ` | |  ___/|  _  /| |  | | |    |  __|  \___ \| |  | |
 | |     _| |_| |\  |/ ____ \| |____ _| |_ / /__ / ____ \ |____ _| || |__| | |\  | | |    | | \ \| |__| | |____| |____ ____) | |__| |
 |_|    |_____|_| \_/_/    \_\______|_____/_____/_/    \_\_____|_____\____/|_| \_| |_|    |_|  \_\\____/ \_____|______|_____/ \____/

*/

/*
WARNING! Esta función ejecuta pthread_mutex_unlock(&mtx_diccionario_procesos);

*/
void liberar_proceso(char * pid, t_destructor_proceso destructor) {
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento liberar un proceso que no está creado. PID %s", pid);
        pthread_exit(NULL);
    }

    pthread_mutex_lock(&(proceso->mtx_proceso));

    // Logueo las metricas
    log_info(logger, "## PID: %s - Proceso Destruido - Métricas - Acc.T.Pag: %u; Inst.Sol.: %u; SWAP: %u; Mem.Prin.: %u; Lec.Mem.: %u; Esc.Mem.: %u", pid, proceso->metricas->accesos_tablas, proceso->metricas->instrucciones_solicitadas, proceso->metricas->bajadas_swap, proceso->metricas->subidas_memoria, proceso->metricas->lecturas_memoria, proceso->metricas->escrituras_memoria);

    // Remuevo el proceso del diccionario, pasandole la funcion que destruye el proceso
    dictionary_remove(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);

    liberar_estructura_proceso(proceso, destructor);

    espero_retardo_memoria();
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
    pthread_mutex_unlock(&(proceso->mtx_proceso));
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
        // Primero libero los frames de la memoria principal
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

void hacer_memory_dump_proceso(uint32_t pid_original) {
    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    pthread_mutex_lock(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_get(procesos, pid);

    if (proceso == NULL) {
        log_error(logger, "[MEMORIA] - Se intento hacer memoory dump de un proceso que no se creo. PID %u", pid_original);
        pthread_exit(NULL);
    }

    pthread_mutex_lock(&(proceso->mtx_proceso));

    // Obtengo la timestamp y creo el nombre del archivo
    char * timestamp = obtener_timestamp();
    char * nombre_archivo = malloc((strlen(pid) + strlen(timestamp) + 6));
    if (nombre_archivo == NULL) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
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
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - Error al crear el archivo de dump para el proceso PID: %u", pid_original);
        return;
    }

    t_operacion_tabla_argumentos * operacion = (t_operacion_tabla_argumentos *)malloc(sizeof(t_operacion_tabla_argumentos));
    if (operacion == NULL) {
        pthread_mutex_unlock(&(proceso->mtx_proceso));
        log_error_and_abort(logger, "[MEMORIA] - No hay suficiente memoria para la estructura de la operacion");
        return;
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

    pthread_mutex_unlock(&(proceso->mtx_proceso));

    espero_retardo_memoria();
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

uint8_t reservar_frames(uint32_t paginas) {
    // Se fija si puede asignar los frames, los reserva si es posible
    pthread_mutex_lock(&mtx_reserva_frames);
    if (frames_disponibles < paginas) {
        pthread_mutex_unlock(&mtx_reserva_frames);
        log_warning(logger, "[MEMORIA] - No se cuenta con el espacio de memoria necesario para cargar el proceso");
        return (uint8_t)0U;
    }
    frames_disponibles -= paginas;
    pthread_mutex_unlock(&mtx_reserva_frames);
    return (uint8_t)1U;
}

void disponibilizar_frames(uint32_t paginas) {
    pthread_mutex_lock(&mtx_reserva_frames);
    frames_disponibles += paginas;
    pthread_mutex_unlock(&mtx_reserva_frames);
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

void espero_retardo_memoria() {
    usleep(memconfig.retardo_memoria * 1000);
}