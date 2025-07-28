#include <ciclo_ejecucion.h>

pthread_mutex_t lock_queue_interrupciones_pendientes;
t_queue * interrupciones_pendientes;

uint32_t pid_actual = -1;
uint32_t pc_actual = -1;

void inicializar_estructuras_ciclo_ejecucion() {
    interrupciones_pendientes = queue_create();
    if (interrupciones_pendientes == NULL) {
        log_error_and_abort(logger, "[CICLO_EJECUCION] No ha sido posible crear la cola de interrupciones pendientes");
    }
    mutex_init_or_error(&lock_queue_interrupciones_pendientes);
}

void finalizar_semaforos_ciclo_ejecucion() {
    pthread_mutex_destroy(&lock_queue_interrupciones_pendientes);
    queue_destroy_and_destroy_elements(interrupciones_pendientes, free);
}

t_paquete * check_interrupts() {
    t_paquete * respuesta_interrupcion = NULL;
    mutex_lock_or_error(&lock_queue_interrupciones_pendientes);
    while (!queue_is_empty(interrupciones_pendientes)) {
        uint32_t * pid_interrupcion = queue_pop(interrupciones_pendientes);
        if (respuesta_interrupcion == NULL) {
            if (*pid_interrupcion == pid_actual) {
                t_buffer * buffer_respuesta = buffer_create(2 * sizeof(uint32_t));
                buffer_add_uint32(buffer_respuesta, pid_actual);
                buffer_add_uint32(buffer_respuesta, pc_actual);
                respuesta_interrupcion = crear_paquete(CPU_INTERRUPCION, buffer_respuesta);
            } else {
                log_warning(logger, "[CICLO-EJECUCION] La interrupción que estaba pendiente pertenecía a otro proceso, será ignorada. PID Actual: %u, PID Interrupcion solicitada: %u", pid_actual, *pid_interrupcion);
            }
        } else {
            log_warning(logger, "[CICLO-EJECUCION] Ya se aceptó una solicitud de desalojo para el proceso %u. Las solicitud actual será ignorada por resultar redundante. PID Actual: %u, PID Interrupcion solicitada: %u", pid_actual, pid_actual, *pid_interrupcion);
        }
        free(pid_interrupcion);
    }
    mutex_unlock_or_error(&lock_queue_interrupciones_pendientes);
    return respuesta_interrupcion;
}

t_list * fetch() {
    log_info(logger, "## PID: %u - FETCH - Program Counter: %u", pid_actual, pc_actual);

    char * instruccion_mas_argumentos = memoria_obtener_instruccion_y_argumentos(pid_actual, pc_actual);
    t_list * lista_datos = list_create();
    if (lista_datos == NULL) {
        log_error_and_abort(logger, "[CPU-CICLO_EJECUCION] Error al crear la lista de datos_leidos para procesar la instrucción");
    }

    char ** partes = string_split(instruccion_mas_argumentos, " ");
    int cant_partes = string_array_size(partes);
    for (int i = 0; i < cant_partes; i++) {
        list_add(lista_datos, string_duplicate(partes[i]));
    }
    string_array_destroy(partes);
    free(instruccion_mas_argumentos);
    return lista_datos; // Lista conteniendo la instrucción en la primer posición y los argumentos en las siguientes
}

instruccion_decodificada_t * decode(t_list * datos_en_crudo) {
    char * str_instruccion = list_remove(datos_en_crudo, 0); // El primer elemento de la lista es el str de la instrucción

    instruccion_decodificada_t * instruccion_decodificada = malloc(sizeof(instruccion_decodificada_t));
    if (instruccion_decodificada == NULL) {
        log_error_and_abort(logger, "[CICLO_EJECUCION] No hay memoria suficiente para crear las estructuras necesarias");
    }

    instruccion_decodificada->instruccion = instruccion_desde_string(str_instruccion);
    // Como ya le sacamos la posición 0 que contenía la instrucción, lo que resta son los argumentos
    instruccion_decodificada->argumentos = datos_en_crudo;
    free(str_instruccion);
    return instruccion_decodificada;
}

/*
    Ejecuta la instrucción recibida

    @param instruccion Instrucción a ejecutar
    @param pc_siguiente Puntero a la variable conteniendo el numero de la proxima instrucción. En caso de que se ejecute un JUMP, se actualizará el valor de pc_siguiente

*/
t_paquete * execute(instruccion_decodificada_t * instruccion, uint32_t * pc_prox_instruccion) {
    t_buffer * buffer_respuesta = NULL;

    // Logueo los logs obligatorios
    loguear_execute(instruccion);

    switch (instruccion->instruccion) {
    case INSTR_NOOP:
        return NULL;

    case INSTR_GOTO:
        *pc_prox_instruccion = (uint32_t)atol(list_get(instruccion->argumentos, 0));
        return NULL;

    case INSTR_IO:
        // PID + PC + tamaño string en buffer + uint32 para el tiempo de ejecucion
        buffer_respuesta = buffer_create(sizeof(uint32_t) + sizeof(uint32_t) + buffer_calculate_string_size_on_buffer(list_get(instruccion->argumentos, 0)) + sizeof(uint32_t));
        buffer_add_uint32(buffer_respuesta, pid_actual);
        buffer_add_uint32(buffer_respuesta, *pc_prox_instruccion);
        buffer_add_string(buffer_respuesta, list_get(instruccion->argumentos, 0));
        buffer_add_uint32(buffer_respuesta, (uint32_t)atol(list_get(instruccion->argumentos, 1)));
        return crear_paquete(CPU_SYSCALL_IO, buffer_respuesta);

    case INSTR_INIT_PROC:
        // PID + PC + tamaño string en buffer + uint32 para el tamaño del proceso
        buffer_respuesta = buffer_create(sizeof(uint32_t) + sizeof(uint32_t) + buffer_calculate_string_size_on_buffer(list_get(instruccion->argumentos, 0)) + sizeof(uint32_t));
        buffer_add_uint32(buffer_respuesta, pid_actual);
        buffer_add_uint32(buffer_respuesta, *pc_prox_instruccion);
        buffer_add_string(buffer_respuesta, list_get(instruccion->argumentos, 0));
        buffer_add_uint32(buffer_respuesta, (uint32_t)atol(list_get(instruccion->argumentos, 1)));
        return crear_paquete(CPU_SYSCALL_INIT_PROC, buffer_respuesta);

    case INSTR_DUMP_MEMORY:
        // PID + PC
        buffer_respuesta = buffer_create(sizeof(uint32_t) + sizeof(uint32_t));
        buffer_add_uint32(buffer_respuesta, pid_actual);
        buffer_add_uint32(buffer_respuesta, *pc_prox_instruccion);
        return crear_paquete(CPU_SYSCALL_DM, buffer_respuesta);

    case INSTR_EXIT:
        // PID + PC
        buffer_respuesta = buffer_create(sizeof(uint32_t) + sizeof(uint32_t));
        buffer_add_uint32(buffer_respuesta, pid_actual);
        buffer_add_uint32(buffer_respuesta, *pc_prox_instruccion);
        return crear_paquete(CPU_FINALIZO_PROC, buffer_respuesta);

    case INSTR_READ:
        char * lectura = leer_de_memoria(pid_actual, (uint32_t)atol(list_get(instruccion->argumentos, 0)), (uint32_t)atol(list_get(instruccion->argumentos, 1)));
        log_debug(logger, "[CICLO_EJECUCION] Se leyo de memoria: %.*s", (uint32_t)atol(list_get(instruccion->argumentos, 1)), lectura);
        free(lectura);
        return NULL;

    case INSTR_WRITE:
        escribir_en_memoria(pid_actual, (uint32_t)atol(list_get(instruccion->argumentos, 0)), list_get(instruccion->argumentos, 1));
        return NULL;

    default:
        log_error_and_abort(logger, "[CICLO_EJECUCION] No se reconocio la instruccion a ejecutar. Instruccion: %d", instruccion->instruccion);
        return NULL;
    }
}

// Funcion para loguear los logs obligatorios desde instruccion_decodificada_t (la verdad quedo bastante mas compleja de lo que pensaba y no se si vale la pena)
void loguear_execute(instruccion_decodificada_t * instruccion) {
    const char * nombre_instruccion = obtener_nombre_instruccion(instruccion->instruccion);
    size_t tamanio_log_variable = strlen(nombre_instruccion) + 1;
    char * log_variable = malloc(tamanio_log_variable);
    *log_variable = '\0';
    strncat(log_variable, nombre_instruccion, tamanio_log_variable);

    if (instruccion->argumentos != NULL && !list_is_empty(instruccion->argumentos)) {
        t_list_iterator * it = list_iterator_create(instruccion->argumentos);
        char * arg1 = (char *)list_iterator_next(it);
        tamanio_log_variable += (3 + strlen(arg1));
        void * temp1 = realloc(log_variable, tamanio_log_variable);
        if (temp1 == NULL) {
            log_error_and_abort(logger, "[CICLO_EJECUCION] No se pudo asignar memoria para el log obliigatorio de execute. PID %u", pid_actual);
        }
        log_variable = (char *)temp1;
        strncat(log_variable, " - ", 4);
        strncat(log_variable, arg1, strlen(arg1));

        while (list_iterator_has_next(it)) {
            char * arg = (char *)list_iterator_next(it);
            tamanio_log_variable += (2 + strlen(arg));
            void * temp = realloc(log_variable, tamanio_log_variable);
            if (temp == NULL) {
                log_error_and_abort(logger, "[CICLO_EJECUCION] No se pudo asignar memoria para el log obliigatorio de execute. PID %u", pid_actual);
            }
            log_variable = (char *)temp;
            strncat(log_variable, ", ", 3);
            strncat(log_variable, arg, strlen(arg));
        }
        list_iterator_destroy(it);
    }

    log_info(logger, "## PID: %u - Ejecutando: %s", pid_actual, log_variable);
    free(log_variable);
}

void _destruir_instruccion_descodificada(instruccion_decodificada_t * instruccion) {
    list_destroy_and_destroy_elements(instruccion->argumentos, free);
    free(instruccion);
}

t_paquete * ejecutar_proceso(uint32_t pid, uint32_t pc) {
    pid_actual = pid;
    pc_actual = pc;

    t_paquete * respuesta_kernel = NULL;
    uint32_t pc_proxima_instruccion;
    while (respuesta_kernel == NULL) {
        pc_proxima_instruccion = pc_actual + 1; // Inicialmente asumimos que la proxima instrucción será la inmeditamente siguiente

        t_list * datos_en_crudo = fetch();
        instruccion_decodificada_t * instruccion_decodificada = decode(datos_en_crudo);
        respuesta_kernel = execute(instruccion_decodificada, &pc_proxima_instruccion);
        _destruir_instruccion_descodificada(instruccion_decodificada);

        // Actualizamos el PC según corresponda. Nota: la función execute puede modificar pc_proxima_instruccion si fuese necesario
        pc_actual = pc_proxima_instruccion;

        if (respuesta_kernel == NULL) {
            respuesta_kernel = check_interrupts();
        } else {
            // En caso de que el CPU ya fuese a retornar pero se produjo un desalojo, la interrupción debe ser atendida pero sin tener efecto en el proceso
            t_paquete * respuesta_interrupcion = check_interrupts();
            if (respuesta_interrupcion != NULL) {
                destruir_paquete(respuesta_interrupcion);
            }
        }
    }

    eliminar_entradas_cache();
    tlb_limpiar();
    // Volvemos a dejar un PID inválido en caso de que llegue una interrupción rezagada
    pid_actual = -1;
    return respuesta_kernel;
}