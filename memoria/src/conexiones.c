#include <conexiones.h>

int iniciar_servidor() {
    int server_socket_fd = crear_servidor_escucha_con_config("PUERTO_ESCUCHA", true);

    pthread_t hilo;

    if (pthread_create(&hilo, NULL, aceptar_nuevas_conexiones, &server_socket_fd) != 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al inicializacion de escucha de nuevas conexiones");
        return 1;
    }

    log_trace(logger, "[MEMORIA] - Iniciando escucha de conexiones nuevas");

    if (pthread_join(hilo, NULL) != 0) {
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
    int server_socket_fd = *(int *)server_socket_fd_ptr;

    while (true) {
        struct sockaddr_in client_addr;
        socklen_t client_addr_len = sizeof(client_addr);
        int client_socket_fd = accept(server_socket_fd, (struct sockaddr *)&client_addr, &client_addr_len);

        if (client_socket_fd == -1) {
            log_error(logger, "[MEMORIA] - Error al inicializar el socket de cliente");
            continue;
        }

        t_paquete * paquete = recibir_paquete(client_socket_fd);

        switch (paquete->codigo_operacion) {
        case CONEXION_KERNEL_MEMORIA: {
            log_info(logger, "## Kernel Conectado - FD del socket: %d", client_socket_fd);

            pthread_t thread_id;
            pthread_create(&thread_id, NULL, (void *)manejar_kernel, &client_socket_fd);
            pthread_detach(thread_id);
            break;
        }
        case CONEXION_CPU_MEMORIA: {
            log_info(logger, "## CPU Conectado - FD del socket: %d", client_socket_fd);

            handshake_cpu(client_socket_fd);

            pthread_t thread_id;
            pthread_create(&thread_id, NULL, (void *)manejar_cpu, &client_socket_fd);
            pthread_detach(thread_id);
            break;
        }
        default: {
            log_error_and_abort(logger, "[MEMORIA] - Codigo de operacion desconocido %d", paquete->codigo_operacion);
        }
        }

        destruir_paquete(paquete);
    }
}

void handshake_cpu(int client_socket_fd) {
    t_buffer * buffer = buffer_create(sizeof(memconfig.cantidad_niveles) + sizeof(memconfig.tamanio_pagina) + sizeof(memconfig.entradas_por_tabla));
    buffer_add_uint32(buffer, memconfig.cantidad_niveles);
    buffer_add_uint32(buffer, memconfig.tamanio_pagina);
    buffer_add_uint32(buffer, memconfig.entradas_por_tabla);

    t_paquete * paquete = crear_paquete(CONEXION_CPU_MEMORIA, buffer);
    ssize_t bytes_enviados = enviar_paquete(client_socket_fd, paquete, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al enviar respuesta al cpu");
        return;
    }

    destruir_paquete(paquete);
}