#include <conexiones.h>

int iniciar_servidor() {
    int server_socket_fd = crear_servidor_escucha_con_config("PUERTO_ESCUCHA", true);

    pthread_t hilo;

    int * _fd_permanente_socket = malloc(sizeof(int));
    if (_fd_permanente_socket == NULL) {
        log_error_and_abort(logger, "[CONEXIONES] No hay memoria suficiente para crear las estructuras necesarias");
    }
    *_fd_permanente_socket = server_socket_fd;
    if (pthread_create(&hilo, NULL, aceptar_nuevas_conexiones, _fd_permanente_socket) != 0) {
        log_error_and_abort(logger, "[CONEXIONES] - Error al inicializacion de escucha de nuevas conexiones");
    }

    log_trace(logger, "[CONEXIONES] - Iniciando escucha de conexiones nuevas");

    if (pthread_join(hilo, NULL) != 0) {
        log_error_and_abort(logger, "[CONEXIONES] - Error al intentar hacer join a las escuchas de conexiones nuevas");
    }

    return server_socket_fd;
}

void finalizar_servidor(int server_socket_fd) {
    shutdown(server_socket_fd, SHUT_RDWR);
    liberar();
}

void * aceptar_nuevas_conexiones(void * server_socket_fd_ptr) {
    bool shutdown = false;
    int server_socket_fd = *((int *)server_socket_fd_ptr);

    log_trace(logger, "[CONEXIONES] Se asocio el socket %d al servidor de escucha", server_socket_fd);
    while (!shutdown) {
        int client_socket_fd = accept(server_socket_fd, NULL, NULL);

        if (client_socket_fd == -1) {
            log_error_and_abort(logger, "[CONEXIONES] - Error al inicializar el socket de cliente");
        }

        int optval = 1;
        if (setsockopt(client_socket_fd, IPPROTO_TCP, TCP_NODELAY, &optval, sizeof(optval)) < 0) {
            log_warning(logger, "[CONEXIONES] No ha sido posible configurar el socket cliente %d con la flag TCP_NODELAY. Error: %s", client_socket_fd, strerror(errno));
        } else {
            log_trace(logger, "[CONEXIONES] Se configuro el socket %d con la flag TCP_NODELAY", client_socket_fd);
        }

        int * _client_socket_fd = malloc(sizeof(int));
        if (_client_socket_fd == NULL) {
            log_error_and_abort(logger, "[CONEXIONES] No hay memoria suficiente para crear las estructuras necesarias");
        }
        *_client_socket_fd = client_socket_fd;

        log_trace(logger, "[CONEXIONES] Se recibió una nueva conexión. Se le asignó el socket: %d", client_socket_fd);

        t_paquete * solicitud_handshake = recibir_paquete(client_socket_fd);

        switch (solicitud_handshake->codigo_operacion) {
        case CONEXION_KERNEL_MEMORIA: {
            log_info(logger, "## Kernel Conectado - FD del socket: %d", client_socket_fd);

            ssize_t bytes_enviados = enviar_handshake(client_socket_fd, RESPUESTA_CONEXION_KERNEL_MEMORIA);
            if (bytes_enviados <= 0) {
                log_error_and_abort(logger, "[CONEXIONES] Se ha producido un error al enviar el paquete con la respuesta al kernel. Error: %s", strerror(errno));
            }

            pthread_t thread_id;
            pthread_create(&thread_id, NULL, (void *)manejar_kernel, _client_socket_fd);
            pthread_detach(thread_id);
            break;
        }
        case CONEXION_CPU_MEMORIA: {
            log_trace(logger, "## CPU Conectado - FD del socket: %d", client_socket_fd);

            ssize_t bytes_enviados = enviar_handshake(client_socket_fd, RESPUESTA_CONEXION_CPU_MEMORIA);
            if (bytes_enviados <= 0) {
                log_error_and_abort(logger, "[CONEXIONES] Se ha producido un error al enviar el paquete con la respuesta al cpu. Error: %s", strerror(errno));
            }

            pthread_t thread_id;
            pthread_create(&thread_id, NULL, (void *)manejar_cpu, _client_socket_fd);
            pthread_detach(thread_id);
            break;
        }
        case SHUTDOWN_MEMORIA: {
            log_debug(logger, "[CONEXIONES] - KERNEL Informo el fin de la ejecucion - FD del socket: %d", client_socket_fd);
            shutdown = true;
            free(_client_socket_fd);
            cerrar_conexion(client_socket_fd);
            break;
        }
        default: {
            log_error_and_abort(logger, "[CONEXIONES] - Codigo de operacion desconocido %d", solicitud_handshake->codigo_operacion);
        }
        }

        destruir_paquete(solicitud_handshake);
    }
    free(server_socket_fd_ptr);
    return NULL;
}