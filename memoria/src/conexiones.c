#include <conexiones.h>

int iniciar_servidor() {
    int server_socket_fd = crear_servidor_escucha_con_config("PUERTO_ESCUCHA", true);

    pthread_t hilo;

    // TODO Chequear que esto conecte con ambos el kernel y el cpu
    if (pthread_create(&hilo, NULL, aceptar_nuevas_conexiones, &server_socket_fd) != 0) {
        log_error_and_abort(logger, "Error al inicializacion de escucha de nuevas conexiones");
        return 1;
    }

    log_trace(logger, "Memoria: Iniciando escucha de conexiones nuevas");

    if (pthread_join(hilo, NULL) != 0) {
        log_error_and_abort(logger, "Error al inicializacion de escucha de nuevas conexiones");
        return 1;
    }

    return server_socket_fd;
}

void finalizar_servidor(int server_socket_fd) {
    shutdown(server_socket_fd, SHUT_RDWR);
    liberar();
}

void * aceptar_nuevas_conexiones(void * server_socket_fd_ptr) {
    int server_socket_fd = *(int *)server_socket_fd_ptr;

    while (true) {
        struct sockaddr_in client_addr;
        socklen_t client_addr_len = sizeof(client_addr);
        int client_socket_fd = accept(server_socket_fd, (struct sockaddr *)&client_addr, &client_addr_len);

        if (client_socket_fd == -1) {
            log_error_and_abort(logger, "Error al inicializar el socket de cliente");
            continue;
        }

        t_paquete * paquete = recibir_paquete(client_socket_fd);

        switch (paquete->codigo_operacion) {
        case CONEXION_KERNEL: {
            log_info(logger, "## Kernel Conectado - FD del socket: %d", client_socket_fd);

            pthread_t thread_id;
            pthread_create(&thread_id, NULL, (void *)manejar_kernel, (void *)(intptr_t)client_socket_fd);
            pthread_detach(thread_id);
            break;
        }
        case CONEXION_CPU_MEMORIA: {
            log_info(logger, "## CPU Conectado - FD del socket: %d", client_socket_fd);

            pthread_t thread_id;
            pthread_create(&thread_id, NULL, (void *)manejar_cpu, (void *)(intptr_t)client_socket_fd);
            pthread_detach(thread_id);
            break;
        }
        default: {
            log_error_and_abort(logger, "Codigo de operacion desconocido %d", paquete->codigo_operacion);
        }
        }

        destruir_paquete(paquete);
    }
}

void enviar_paquete_confirmacion(int client_socket_fd, enum codigo_operacion codigo_operacion) {
    char * mensaje = "OK";
    t_buffer * buffer = buffer_create(string_length(mensaje) + 1);
    buffer_add_string(buffer, mensaje);

    t_paquete * paquete = crear_paquete(codigo_operacion, buffer);
    ssize_t bytes_enviados = enviar_paquete(client_socket_fd, paquete, 0);

    if (bytes_enviados <= 0) {
        log_error(logger, "Error al enviar respuesta al modulo solicitante");
    }

    destruir_paquete(paquete);
}