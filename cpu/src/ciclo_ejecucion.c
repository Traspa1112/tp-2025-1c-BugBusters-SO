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
    // FIXME: Armar funcion para serializar el log obligatorio a partir de instruccion_decodificada_t para evitar repeticion de lógica
    t_buffer * buffer_respuesta = NULL;
    switch (instruccion->instruccion) {
    case INSTR_NOOP:
        log_info(logger, "## PID: %u - Ejecutando: NOOP", pid_actual);
        break;

    case INSTR_GOTO:
        log_info(logger, "## PID: %u - Ejecutando: GOTO - %s", pid_actual, (char *)list_get(instruccion->argumentos, 0));
        *pc_prox_instruccion = (uint32_t)atol(list_get(instruccion->argumentos, 0));
        break;

    case INSTR_IO:
        log_info(logger, "## PID: %u - Ejecutando: IO - %s, %s", pid_actual, (char *)list_get(instruccion->argumentos, 0), (char *)list_get(instruccion->argumentos, 1));
        // PID + PC + tamaño string en buffer + uint32 para el tiempo de ejecucion
        buffer_respuesta = buffer_create(sizeof(uint32_t) + sizeof(uint32_t) + buffer_calculate_string_size_on_buffer(list_get(instruccion->argumentos, 0)) + sizeof(uint32_t));
        buffer_add_uint32(buffer_respuesta, pid_actual);
        buffer_add_uint32(buffer_respuesta, *pc_prox_instruccion);
        buffer_add_string(buffer_respuesta, list_get(instruccion->argumentos, 0));
        buffer_add_uint32(buffer_respuesta, (uint32_t)atol(list_get(instruccion->argumentos, 1)));
        return crear_paquete(CPU_SYSCALL_IO, buffer_respuesta);

    case INSTR_INIT_PROC:
        log_info(logger, "## PID: %u - Ejecutando: INIT_PROC - %s, %s", pid_actual, (char *)list_get(instruccion->argumentos, 0), (char *)list_get(instruccion->argumentos, 1));
        // PID + PC + tamaño string en buffer + uint32 para el tamaño del proceso
        buffer_respuesta = buffer_create(sizeof(uint32_t) + sizeof(uint32_t) + buffer_calculate_string_size_on_buffer(list_get(instruccion->argumentos, 0)) + sizeof(uint32_t));
        buffer_add_uint32(buffer_respuesta, pid_actual);
        buffer_add_uint32(buffer_respuesta, *pc_prox_instruccion);
        buffer_add_string(buffer_respuesta, list_get(instruccion->argumentos, 0));
        buffer_add_uint32(buffer_respuesta, (uint32_t)atol(list_get(instruccion->argumentos, 1)));
        return crear_paquete(CPU_SYSCALL_INIT_PROC, buffer_respuesta);

    case INSTR_DUMP_MEMORY:
        log_info(logger, "## PID: %u - Ejecutando: DUMP_MEMORY", pid_actual);
        // PID + PC
        buffer_respuesta = buffer_create(sizeof(uint32_t) + sizeof(uint32_t));
        buffer_add_uint32(buffer_respuesta, pid_actual);
        buffer_add_uint32(buffer_respuesta, *pc_prox_instruccion);
        return crear_paquete(CPU_SYSCALL_DM, buffer_respuesta);

    case INSTR_EXIT:
        log_info(logger, "## PID: %u - Ejecutando: EXIT", pid_actual);
        // PID + PC
        buffer_respuesta = buffer_create(sizeof(uint32_t) + sizeof(uint32_t));
        buffer_add_uint32(buffer_respuesta, pid_actual);
        buffer_add_uint32(buffer_respuesta, *pc_prox_instruccion);
        return crear_paquete(CPU_FINALIZO_PROC, buffer_respuesta);

    case INSTR_READ:
        log_info(logger, "## PID: %u - Ejecutando: READ - %s, %s", pid_actual, (char *)list_get(instruccion->argumentos, 0), (char *)list_get(instruccion->argumentos, 1));

        char * dato_leido = leer_de_memoria(pid_actual, (uint32_t)atol(list_get(instruccion->argumentos, 0)), (uint32_t)atol(list_get(instruccion->argumentos, 1)));
        free(dato_leido);
        break;
    case INSTR_WRITE:
        log_info(logger, "## PID: %u - Ejecutando: WRITE - %s, %s", pid_actual, (char *)list_get(instruccion->argumentos, 0), (char *)list_get(instruccion->argumentos, 1));

        escribir_en_memoria(pid_actual, (uint32_t)atol(list_get(instruccion->argumentos, 0)), list_get(instruccion->argumentos, 1));
        break;
    }
    return NULL;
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