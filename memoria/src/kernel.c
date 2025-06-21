#include <kernel.h>

// TODO: modificar codigos de operacion
void * manejar_kernel(void * client_socket_fd_ptr) {
    int client_socket_fd = (int)(intptr_t)client_socket_fd_ptr;
    free(client_socket_fd_ptr);

    while (true) {
        t_paquete * paquete = recibir_paquete(client_socket_fd);

        switch (paquete->codigo_operacion) {
        case SOLICITUD_CREACION_PROCESO_EN_MEMORIA: {
            nuevo_proceso(paquete, client_socket_fd);
            break;
        }
        case DESTRUIR_PROCESO: {
            destruir_proceso(paquete, client_socket_fd);
            break;
        }
        case SOLICITUD_ENVIO_PROCESO_A_SWAP: {
            suspender_proceso(paquete, client_socket_fd);
            break;
        }
        case SOLICITUD_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL: {
            dessuspender_proceso(paquete, client_socket_fd);
            break;
        }
        case MEMORY_DUMP: {
            memory_dump_proceso(paquete, client_socket_fd);
            break;
        }
        default: {
            log_error_and_abort(logger, "Codigo de operacion desconocido %d", paquete->codigo_operacion);
        }
        }

        destruir_paquete(paquete);
    }

    close(client_socket_fd);
    return NULL;
}

void nuevo_proceso(t_paquete * paquete, int client_socket_fd) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t tamanio = buffer_read_uint32(paquete->buffer);
    char * archivo_codigo = buffer_read_string(paquete->buffer, NULL);

    uint8_t exito = crear_proceso(pid, archivo_codigo, tamanio);

    enviar_paquete_confirmacion_kernel(pid, exito, RESPUESTA_CREACION_PROCESO_EN_MEMORIA, client_socket_fd);

    log_info(logger, "## PID: %d - Proceso Creado - Tamaño: %d", pid, tamanio);
    free(archivo_codigo);
}

void destruir_proceso(t_paquete * paquete, int client_socket_fd) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);

    liberar_proceso(pid);

    // TODO Es necesario enviar una confirmacion? No lo especifica en el tp

    // Se loguea en la misma funcion que destruye ya que tambien se destruye la estructura que guarda las metricas
}

void suspender_proceso(t_paquete * paquete, int client_socket_fd) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    // TODO Es necesario enviar una confirmacion? No lo especifica en el tp

    // TODO: suspender proceso
}

void dessuspender_proceso(t_paquete * paquete, int client_socket_fd) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    int exito = 1; // TODO enviar valor de exito verdadero

    enviar_paquete_confirmacion_kernel(pid, exito, RESPUESTA_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL, client_socket_fd);

    // TODO: des-suspender proceso
}

void memory_dump_proceso(t_paquete * paquete, int client_socket_fd) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);

    hacer_memory_dump_proceso(pid);

    // TODO Es necesario enviar una confirmacion? No lo especifica en el tp

    log_info(logger, "## PID: %d - Memory Dump solicitado", pid);
}

void enviar_paquete_confirmacion_kernel(uint32_t pid, uint8_t exito, enum codigo_operacion codigo, int client_socket_fd) {
    t_buffer * buffer = buffer_create(sizeof(pid) + sizeof(exito));
    buffer_add_uint32(buffer, pid);
    buffer_add_uint8(buffer, exito);

    t_paquete * paquete = crear_paquete(codigo, buffer);
    ssize_t bytes_enviados = enviar_paquete(client_socket_fd, paquete, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "Error al enviar respuesta al modulo solicitante");
    }

    destruir_paquete(paquete);
}