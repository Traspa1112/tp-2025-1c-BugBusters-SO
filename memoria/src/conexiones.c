#include <conexiones.h>

int iniciar_servidor() {
    int server_socket_fd = crear_servidor_escucha_con_config("PUERTO_ESCUCHA", true);

    pthread_t hilo;

    int * _fd_permanente_socket = malloc(sizeof(int));
    if (_fd_permanente_socket == NULL) {
        log_error_and_abort(logger, "[MEMORIA] No hay memoria suficiente para crear las estructuras necesarias");
    }
    *_fd_permanente_socket = server_socket_fd;
    if (pthread_create(&hilo, NULL, aceptar_nuevas_conexiones, _fd_permanente_socket) != 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializacion de escucha de nuevas conexiones");
        return 1;
    }

    log_trace(logger, "[MEMORIA] - Iniciando escucha de conexiones nuevas");

    if (pthread_detach(hilo) != 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializacion de escucha de nuevas conexiones");
        return 1;
    }

    return server_socket_fd;
}

void finalizar_servidor(int server_socket_fd) {
    shutdown(server_socket_fd, SHUT_RDWR);
    finalizar_memoria();
    liberar();
}

void * aceptar_nuevas_conexiones(void * server_socket_fd_ptr) {
    int server_socket_fd = *((int *)server_socket_fd_ptr);

    log_trace(logger, "[MEMORIA] Se asocio el socket %d al servidor de escucha", server_socket_fd);
    while (true) {
        int client_socket_fd = accept(server_socket_fd, NULL, NULL);

        if (client_socket_fd == -1) {
            log_error_and_abort(logger, "[MEMORIA] - Error al inicializar el socket de cliente");
        }

        int * _client_socket_fd = malloc(sizeof(int));
        if (_client_socket_fd == NULL) {
            log_error_and_abort(logger, "[MEMORIA-CONEXIONES] No hay memoria suficiente para crear las estructuras necesarias");
        }
        *_client_socket_fd = client_socket_fd;

        log_debug(logger, "[CONEXIONES] Se recibió una nueva conexión. Se le asignó el socket: %d", client_socket_fd);

        t_paquete * solicitud_handshake = recibir_paquete(client_socket_fd);

        t_buffer * buffer_respueta_handshake = NULL;
        t_paquete * respuesta_handshake = NULL;

        switch (solicitud_handshake->codigo_operacion) {
        case CONEXION_KERNEL_MEMORIA: {
            log_info(logger, "## Kernel Conectado - FD del socket: %d", client_socket_fd);

            buffer_respueta_handshake = buffer_create(0);
            respuesta_handshake = crear_paquete(RESPUESTA_CONEXION_KERNEL_MEMORIA, buffer_respueta_handshake);
            ssize_t bytes_enviados = enviar_paquete(client_socket_fd, respuesta_handshake, 0);
            if (bytes_enviados <= 0) {
                log_error_and_abort(logger, "[MEMORIA-CONEXIONES] Se ha producido un error al enviar el paquete con la respuesta al kernel. Error: %s", strerror(errno));
            }
            destruir_paquete(respuesta_handshake);

            pthread_t thread_id;
            pthread_create(&thread_id, NULL, (void *)manejar_kernel, _client_socket_fd);
            pthread_detach(thread_id);
            break;
        }
        case CONEXION_CPU_MEMORIA: {
            log_info(logger, "## CPU Conectado - FD del socket: %d", client_socket_fd);

            buffer_respueta_handshake = buffer_create(0);
            respuesta_handshake = crear_paquete(RESPUESTA_CONEXION_CPU_MEMORIA, buffer_respueta_handshake);
            ssize_t bytes_enviados = enviar_paquete(client_socket_fd, respuesta_handshake, 0);
            if (bytes_enviados <= 0) {
                log_error_and_abort(logger, "[MEMORIA-CONEXIONES] Se ha producido un error al enviar el paquete con la respuesta al cpu. Error: %s", strerror(errno));
            }
            destruir_paquete(respuesta_handshake);

            pthread_t thread_id;
            pthread_create(&thread_id, NULL, (void *)manejar_cpu, _client_socket_fd);
            pthread_detach(thread_id);
            break;
        }
        default: {
            log_error_and_abort(logger, "[MEMORIA] - Codigo de operacion desconocido %d", solicitud_handshake->codigo_operacion);
        }
        }

        destruir_paquete(solicitud_handshake);
    }
}