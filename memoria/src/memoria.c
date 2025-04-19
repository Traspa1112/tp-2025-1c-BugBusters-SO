#include <memoria.h>

t_memconfig memconfig;

void cargar_configuraciones(void){
    memconfig.puerto_memoria = config_get_int_value(config, "PUERTO_ESCUCHA");
    memconfig.tamanio_memoria = config_get_int_value(config, "TAM_MEMORIA");
    memconfig.tamanio_pagina = config_get_int_value(config, "TAM_PAGINA");
    memconfig.entradas_por_tabla = config_get_int_value(config, "ENTRADAS_POR_TABLA");
    memconfig.cantidad_niveles = config_get_int_value(config, "CANTIDAD_NIVELES");
    memconfig.retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
    memconfig.direccion_archivo_swap = config_get_string_value(config, "PATH_SWAPFILE");
    memconfig.retardo_swap = config_get_int_value(config, "RETARDO_SWAP");
    memconfig.log_level = config_get_string_value(config, "LOG_LEVEL");
    memconfig.direccion_carpeta_dump = config_get_string_value(config, "DUMP_PATH");
}

struct addrinfo* crear_direccion(char* ip, int puerto){
    struct addrinfo hints;
    struct addrinfo *server_info = malloc(sizeof(struct addrinfo));

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    char puerto_str[12];
    snprintf(puerto_str, sizeof(puerto_str), "%d", puerto);

    int err = getaddrinfo(ip, puerto_str, &hints, &server_info);

    if (err != 0) {
        log_error(logger, "%s", gai_strerror(err));
        abort();
    }

    return server_info;
}

int crear_socket(struct addrinfo* server_info){
    return socket(server_info->ai_family,
        server_info->ai_socktype,
        server_info->ai_protocol);
}

void* recibir_mensajes(void* socket_desc) {
    int socket_fd = *(int*)socket_desc;
    free(socket_desc);

    char buffer[1024];

    while (true)
    {
        ssize_t bytes_recibidos = recv(socket_fd, buffer, sizeof(buffer), 0);

        if(bytes_recibidos>0)
        {
            buffer[bytes_recibidos] = 0;
            printf("%s\n",buffer);
        }

        if(bytes_recibidos == 0){
            break;
        }
    }

    close(socket_fd);
    return NULL;
}

void escuchar_sockets_clientes(int server_socket_fd){
    while(true){
        struct sockaddr_in client_addr;
        socklen_t client_addr_len = sizeof(client_addr);
        int client_socket_fd = accept(server_socket_fd, (struct sockaddr*)&client_addr, &client_addr_len);

        if(client_socket_fd == -1){
            log_error(logger, "Error al inicializar el socket de cliente");
            continue;
        }

        log_info(logger, "## Kernel Conectado - FD del socket: %d", client_socket_fd);

        int* pclient_fd = malloc(sizeof(int));
        *pclient_fd = client_socket_fd;

        pthread_t thread_id;
        pthread_create(&thread_id, NULL, recibir_mensajes, pclient_fd);
        pthread_detach(thread_id);
    }
}