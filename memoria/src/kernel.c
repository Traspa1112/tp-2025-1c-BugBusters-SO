#include <kernel.h>

void * manejar_kernel(void * client_socket_fd_ptr) {
    int socket = *((int *)client_socket_fd_ptr);
    free(client_socket_fd_ptr);

    t_paquete * paquete = recibir_paquete(socket);
    // Cada operacion tiene que destruir el paquete luego de utilizarlo

    switch (paquete->codigo_operacion) {
    case SOLICITUD_CREACION_PROCESO_EN_MEMORIA: {
        nuevo_proceso(socket, paquete);
        break;
    }
    case SOLICITUD_DESTRUCCION_PROCESO: {
        destruir_proceso(socket, paquete);
        break;
    }
    case SOLICITUD_ENVIO_PROCESO_A_SWAP: {
        suspender_proceso(socket, paquete);
        break;
    }
    case SOLICITUD_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL: {
        dessuspender_proceso(socket, paquete);
        break;
    }
    case SOLICITUD_MEMORY_DUMP: {
        memory_dump_proceso(socket, paquete);
        break;
    }
    default: {
        log_error_and_abort(logger, "[MEMORIA-KERNEL] - Codigo de operacion desconocido %d", paquete->codigo_operacion);
    }
    }

    cerrar_conexion(socket);
    return NULL;
}

void nuevo_proceso(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t tamanio = buffer_read_uint32(paquete->buffer);
    char * archivo_codigo = buffer_read_string(paquete->buffer, NULL);
    destruir_paquete(paquete);

    uint8_t codigo_exito = crear_proceso(pid, archivo_codigo, tamanio);

    free(archivo_codigo);

    enviar_paquete_confirmacion_kernel(socket, pid, codigo_exito, RESPUESTA_CREACION_PROCESO_EN_MEMORIA);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_info(logger, "## PID: %u - Proceso Creado - Tamaño: %u", pid, tamanio);
    } else {
        log_debug(logger, "## PID: %u - No se pudo crear proceso - Tamaño: %u", pid, tamanio);
    }
}

void destruir_proceso(int socket, t_paquete * paquete) {
    uint32_t pid_original = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    if (pid == NULL) {
        log_error_and_abort(logger, "[MEMORIA-KERNEL] - No hay memoria suficiente para el pid del proceso. PID %u", pid_original);
    }
    mutex_lock_or_error(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_remove(procesos, pid);
    mutex_unlock_or_error(&mtx_diccionario_procesos);
    free(pid);

    uint8_t codigo_exito;
    if (proceso == NULL) {
        log_error(logger, "[MEMORIA-KERNEL] - Se intento liberar un proceso que no se creo. PID: %u", pid_original);
        codigo_exito = MEMORY_FAILURE;
    } else {
        mutex_lock_or_error(&(proceso->mtx_proceso));

        // Logueo las metricas antes de destruirlas
        log_info(logger, "## PID: %u - Proceso Destruido - Métricas - Acc.T.Pag: %u; Inst.Sol.: %u; SWAP: %u; Mem.Prin.: %u; Lec.Mem.: %u; Esc.Mem.: %u", pid_original, proceso->metricas->accesos_tablas, proceso->metricas->instrucciones_solicitadas, proceso->metricas->bajadas_swap, proceso->metricas->subidas_memoria, proceso->metricas->lecturas_memoria, proceso->metricas->escrituras_memoria);

        if (proceso->esta_en_memoria) {
            codigo_exito = liberar_proceso(proceso, liberar_proceso_memoria);
        } else {
            codigo_exito = liberar_proceso(proceso, liberar_proceso_swap);
        }
    }

    enviar_paquete_confirmacion_kernel(socket, pid_original, codigo_exito, RESPUESTA_DESTRUCCION_PROCESO);

    if (codigo_exito != MEMORY_SUCCESS) {
        log_debug(logger, "## PID: %u - No se pudo destruir el proceso", pid_original);
    }
}

void suspender_proceso(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    uint8_t codigo_exito = enviar_proceso_a_swap(pid);

    enviar_paquete_confirmacion_kernel(socket, pid, codigo_exito, RESPUESTA_ENVIO_PROCESO_A_SWAP);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_debug(logger, "## PID: %u - Proceso suspendido", pid);
    } else {
        log_debug(logger, "## PID: %u - No se pudo suspender el proceso", pid);
    }
}

void dessuspender_proceso(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    uint8_t codigo_exito = recuperar_proceso_de_swap(pid);

    enviar_paquete_confirmacion_kernel(socket, pid, codigo_exito, RESPUESTA_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_debug(logger, "## PID: %u - Proceso des-suspendido", pid);
    } else {
        log_debug(logger, "## PID: %u - No se pudo des-suspender el proceso", pid);
    }
}

void memory_dump_proceso(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    uint8_t codigo_exito = hacer_memory_dump_proceso(pid);

    enviar_paquete_confirmacion_kernel(socket, pid, codigo_exito, RESPUESTA_MEMORY_DUMP);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_info(logger, "## PID: %u - Memory Dump solicitado", pid);
    } else {
        log_debug(logger, "## PID: %u - No se pudo realizar el Memory Dump", pid);
    }
}

void enviar_paquete_confirmacion_kernel(int socket, uint32_t pid, uint8_t codigo_exito, enum codigo_operacion codigo) {
    t_buffer * buffer = buffer_create(sizeof(pid) + sizeof(codigo_exito));
    buffer_add_uint32(buffer, pid);
    buffer_add_uint8(buffer, codigo_exito);

    t_paquete * paquete = crear_paquete(codigo, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA-KERNEL] - Error al enviar respuesta al kernel. PID %u. OpCode: %d", pid, codigo);
    }

    destruir_paquete(paquete);
}