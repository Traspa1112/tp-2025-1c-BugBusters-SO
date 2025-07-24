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
        log_error_and_abort(logger, "[MEMORIA] - Codigo de operacion desconocido %u", paquete->codigo_operacion);
    }
    }

    close(socket);
    return NULL;
}

void nuevo_proceso(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t tamanio = buffer_read_uint32(paquete->buffer);
    char * archivo_codigo = buffer_read_string(paquete->buffer, NULL);
    destruir_paquete(paquete);

    uint8_t exito = crear_proceso(pid, archivo_codigo, tamanio);

    free(archivo_codigo);

    enviar_paquete_confirmacion_kernel(socket, pid, exito, RESPUESTA_CREACION_PROCESO_EN_MEMORIA);

    if (exito) {
        log_info(logger, "## PID: %u - Proceso Creado - Tamaño: %u", pid, tamanio);
    } else {
        log_trace(logger, "## PID: %u - No se pudo crear proceso - Tamaño: %u", pid, tamanio);
    }
}

void destruir_proceso(int socket, t_paquete * paquete) {
    uint32_t pid_original = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    // Lo convierto a char* para poder usarlo en el diccionario comodamente
    char * pid = int_a_cadena(pid_original);
    pthread_mutex_lock(&mtx_diccionario_procesos);
    t_proceso * proceso = (t_proceso *)dictionary_remove(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);

    if (proceso == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - Se intento liberar un proceso que no se creo");
        return;
    }

    pthread_mutex_lock(&(proceso->mtx_proceso));

    if (proceso->esta_en_memoria) {
        liberar_proceso(proceso, pid, liberar_proceso_memoria);
    } else {
        liberar_proceso(proceso, pid, liberar_proceso_swap);
    }

    free(pid);

    enviar_paquete_confirmacion_kernel(socket, pid_original, 1, RESPUESTA_DESTRUCCION_PROCESO);

    // Se loguea en la misma funcion que destruye ya que tambien se destruye la estructura que guarda las metricas
}

void suspender_proceso(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    uint8_t exito = enviar_proceso_a_swap(pid);

    enviar_paquete_confirmacion_kernel(socket, pid, exito, RESPUESTA_ENVIO_PROCESO_A_SWAP);

    if (exito) {
        log_trace(logger, "## PID: %u - Proceso suspendido", pid);
    } else {
        log_trace(logger, "## PID: %u - No se pudo suspender el proceso", pid);
    }
}

void dessuspender_proceso(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    uint8_t exito = recuperar_proceso_de_swap(pid);

    enviar_paquete_confirmacion_kernel(socket, pid, exito, RESPUESTA_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL);

    if (exito) {
        log_trace(logger, "## PID: %u - Proceso des-suspendido", pid);
    } else {
        log_trace(logger, "## PID: %u - No se pudo des-suspender el proceso", pid);
    }
}

void memory_dump_proceso(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    hacer_memory_dump_proceso(pid);

    enviar_paquete_confirmacion_kernel(socket, pid, 1, RESPUESTA_MEMORY_DUMP);

    log_info(logger, "## PID: %u - Memory Dump solicitado", pid);
}

void enviar_paquete_confirmacion_kernel(int socket, uint32_t pid, uint8_t exito, enum codigo_operacion codigo) {
    t_buffer * buffer = buffer_create(sizeof(pid) + sizeof(exito));
    buffer_add_uint32(buffer, pid);
    buffer_add_uint8(buffer, exito);

    t_paquete * paquete = crear_paquete(codigo, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al enviar respuesta al kernel");
        return;
    }

    destruir_paquete(paquete);
}