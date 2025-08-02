#include <utils/comunicaciones.h>

int crear_conexion(char * ip, char * puerto) {
    struct addrinfo hints;
    struct addrinfo * server_info;

    log_trace(logger, "Conectando a Ip=%s Puerto=%s", ip, puerto);

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int err = getaddrinfo(ip, puerto, &hints, &server_info);

    if (err != 0) {
        log_error_and_abort(logger, "%s", gai_strerror(err));
    }

    int socket_cliente = 0;

    socket_cliente = socket(server_info->ai_family,
                            server_info->ai_socktype,
                            server_info->ai_protocol);

    int optval = 1;
    if (setsockopt(socket_cliente, IPPROTO_TCP, TCP_NODELAY, &optval, sizeof(optval)) < 0) {
        log_warning(logger, "[COMUNICACIONES] No ha sido posible configurar el socket %d con la flag TCP_NODELAY. Error: %s", socket_cliente, strerror(errno));
    } else {
        log_trace(logger, "[COMUNICACIONES] Se configuró el socket %d con la flag TCP_NODELAY", socket_cliente);
    }

    if (connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) < 0) {
        log_error_and_abort(logger, "[COMUNICACIONES] Error estableciendo la conexion: %s", strerror(errno));
    }

    freeaddrinfo(server_info);

    return socket_cliente;
}

int crear_servidor_escucha(char * puerto, bool bloqueante) {
    struct addrinfo hints, *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int err = getaddrinfo(NULL, puerto, &hints, &server_info);
    if (err != 0) {
        log_error_and_abort(logger, "%s", gai_strerror(err));
    }

    int fd_escucha = socket(
        server_info->ai_family,
        server_info->ai_socktype,
        server_info->ai_protocol);

    if (fd_escucha < 0) {
        log_error_and_abort(logger, "[COMUNICACIONES] Error obteniendo un socket de escucha para el puerto %s", puerto);
    }

    // Aprovecho el "lazy evaluation" del if para que sólo ejecute la syscall fcntl en caso de que el socket sea no bloqueante
    if (!bloqueante && fcntl(fd_escucha, F_SETFL, O_NONBLOCK) < 0) {
        // Si devuelve negativo, se produjo un error. Lo logueo y finalizo el programa
        log_error_and_abort(logger, "[COMUNICACIONES] Error haciendo el socket de escucha no bloqueante: %s", strerror(errno));
    }

    if (setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int)) < 0) {
        log_error_and_abort(logger, "[COMUNICACIONES] Error configurando el socket de escucha: %s.", strerror(errno));
    }

    if (bind(fd_escucha, server_info->ai_addr, server_info->ai_addrlen) < 0) {
        log_error_and_abort(logger, "[COMUNICACIONES] Error bindeando el socket de escucha: %s.", strerror(errno));
    }

    if (listen(fd_escucha, SOMAXCONN) < 0) {
        log_error_and_abort(logger, "[COMUNICACIONES] Error ejecutando listen en el socket de escucha: %s.", strerror(errno));
    }

    freeaddrinfo(server_info);

    return fd_escucha;
}

int crear_servidor_escucha_con_config(char * config_asociada_al_puerto, bool bloqueante) {
    if (config_has_property(config, config_asociada_al_puerto)) {
        char * puerto = config_get_string_value(config, config_asociada_al_puerto);
        int fd_socket_escucha = crear_servidor_escucha(puerto, bloqueante);
        log_trace(logger, "[COMUNICACIONES] Se creo el servidor de escucha [%s] en el puerto [%s]", config_asociada_al_puerto, puerto);
        return fd_socket_escucha;
    }

    log_error_and_abort(logger, "[COMUNICACIONES] La configuracion [%s] es requerida", config_asociada_al_puerto);
    return 0; // Es para que retorne algo <3
}

void * escuchar_nuevas_conexiones(void * _argumentos) {
    argumentos_escuchar_nuevas_conexiones * argumentos = (argumentos_escuchar_nuevas_conexiones *)_argumentos;
    while (true) {
        int socket_cliente = accept(argumentos->socket_escucha, NULL, NULL);
        if (socket_cliente != -1) {
            int optval = 1;
            if (setsockopt(socket_cliente, IPPROTO_TCP, TCP_NODELAY, &optval, sizeof(optval)) < 0) {
                log_warning(logger, "[COMUNICACIONES] No ha sido posible configurar el socket cliente %d con la flag TCP_NODELAY. Error: %s", socket_cliente, strerror(errno));
            } else {
                log_trace(logger, "[COMUNICACIONES] Se configuró el socket %d con la flag TCP_NODELAY", socket_cliente);
            }

            log_debug(logger, "[COMUNICACIONES] Nueva conexion aceptada [FD server: %d]", argumentos->socket_escucha);
            pthread_t hilo_conexion_inicial;
            int * socket_cliente_permanente = malloc(sizeof(socket_cliente));
            *socket_cliente_permanente = socket_cliente;
            pthread_create(&hilo_conexion_inicial, NULL, argumentos->manejador_conexion_inicial, socket_cliente_permanente);
            pthread_detach(hilo_conexion_inicial);
            log_trace(logger, "[COMUNICACIONES] Se creo un hilo para manejar la nueva conexion aceptada en [FD server: %d]", argumentos->socket_escucha);
        } else {
            // TODO: Implementar funcion para reabrir el puerto de escucha en caso de que se haya cerrado. De esta forma obtendríamos más resiliencia ya que no sería necesario matar todo el proceso en caso de que se produzca un error en el socket
            log_error_and_abort(logger, "[COMUNICACIONES] Se cerró el socket escucha [FD: %d]. Error: %s", argumentos->socket_escucha, strerror(errno));
        }
    }
    free(argumentos);
}

void crear_servidor_con_config_y_escuchar(char * config_asociada_al_puerto, void * (*manejador_conexion_inicial)(void *)) {
    int socket_escucha = crear_servidor_escucha_con_config(config_asociada_al_puerto, true);
    argumentos_escuchar_nuevas_conexiones * argumentos = malloc(sizeof(argumentos_escuchar_nuevas_conexiones));
    argumentos->socket_escucha = socket_escucha;
    argumentos->manejador_conexion_inicial = manejador_conexion_inicial;

    pthread_t hilo;
    pthread_create(&hilo, NULL, escuchar_nuevas_conexiones, argumentos);
    log_trace(logger, "[KERNEL-GENERAL] Se creo un hilo para gestionar las conexiones recibidas por %s", config_asociada_al_puerto);
    pthread_detach(hilo);
}

/*
Recibe un uint16_t representando el valor numérico del código de operación y devuelve el valor casteado a `emun codigo_operacion`

@warning El código de operación debe ser enviado y recibido como un `uint16_t`, nunca el enum directamente ya que esto podría producir inconsistencias
*/
enum codigo_operacion recibir_codigo_operacion(int socket) {
    uint16_t operacion;

    size_t bytes = recv(socket, &operacion, sizeof(operacion), MSG_WAITALL);
    if (bytes <= 0) {
        close(socket);
        // TODO: Mejorar el logueo agregando información más detallada del error
        // log_error_and_abort(logger, "Error o conexion cerrada");
        // TODO: Lo paso a log_error sin abort porque al momento de recibir el paquete aborta en vez de retornar el -1 en los bytes_recibidos
        log_error(logger, "[COMUNICACIONES] Error o conexion cerrada");
        return -1;
    }
    return operacion;
}

t_paquete * crear_paquete(enum codigo_operacion codigo_operacion, t_buffer * buffer) {
    t_paquete * paquete = malloc(sizeof(t_paquete));
    if (paquete == NULL) {
        log_error_and_abort(logger, "[COMUNICACIONES] No hay memoria suficiente para crear el paquete");
    }
    paquete->codigo_operacion = codigo_operacion;
    paquete->buffer = buffer;
    return paquete;
}

void destruir_paquete(t_paquete * paquete) {
    buffer_destroy(paquete->buffer);
    free(paquete);
}

// Enviar paquete simplificado para handshakes, crea y destruye el paquete dentro de la misma funcion
ssize_t enviar_handshake(int socket, enum codigo_operacion opCode) {
    t_buffer * buffer_respueta_handshake = buffer_create(sizeof(uint8_t));
    buffer_add_uint8(buffer_respueta_handshake, (uint8_t)1U);
    t_paquete * respuesta_handshake = crear_paquete(opCode, buffer_respueta_handshake);

    ssize_t bytes_enviados = enviar_paquete(socket, respuesta_handshake, 0);
    destruir_paquete(respuesta_handshake);

    return bytes_enviados;
}

ssize_t enviar_paquete(int socket, t_paquete * paquete, int flags) {
    // Codigo Operación + tamaño buffer + buffer
    uint32_t tamanio_a_enviar = sizeof(uint16_t) + sizeof(uint32_t) + paquete->buffer->size;
    void * a_enviar = malloc(tamanio_a_enviar);
    if (a_enviar == NULL) {
        log_error_and_abort(logger, "[COMUNICACIONES] No hay memoria suficiente para crear el stream a enviar");
    }
    uint32_t offset = 0;

    // Agrego una variable auxiliar para evitar problemas de MSBF vs LSBF al leer directamente los bytes
    uint16_t codigo_operacion = (uint16_t)paquete->codigo_operacion;
    memcpy(a_enviar + offset, &(codigo_operacion), sizeof(uint16_t));
    offset += sizeof(uint16_t);
    memcpy(a_enviar + offset, &(paquete->buffer->size), sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    ssize_t bytes_enviados = send(socket, a_enviar, tamanio_a_enviar, flags);
    free(a_enviar);
    return bytes_enviados;
}

t_paquete * recibir_paquete(int socket) {
    t_paquete * paquete = (t_paquete *)malloc(sizeof(t_paquete));
    if (paquete == NULL) {
        log_error_and_abort(logger, "[COMUNICACIONES] No hay memoria suficiente para crear el paquete");
    }
    log_trace(logger, "[COMUNICACIONES] Esperando recibir paquete en el socket %d", socket);
    paquete->codigo_operacion = recibir_codigo_operacion(socket);
    uint32_t tamanio_buffer;
    ssize_t bytes_recibidos = recv(socket, &tamanio_buffer, sizeof(uint32_t), MSG_WAITALL);
    if (bytes_recibidos <= 0) {
        // Acá no se puede usar `destruir_paquete` porque todavía no se inicializó el buffer
        free(paquete);
        return NULL;
    }

    paquete->buffer = buffer_create(tamanio_buffer);
    if (tamanio_buffer > 0) {
        bytes_recibidos = recv(socket, paquete->buffer->stream, tamanio_buffer, MSG_WAITALL);
        if (bytes_recibidos != tamanio_buffer) {
            destruir_paquete(paquete);
            return NULL;
        }
    }
    log_trace(logger, "[COMUNICACIONES] Se recibió un paquete en el socket %d. Codigo operación: %d. Tamanio: %u", socket, (int)paquete->codigo_operacion, tamanio_buffer);
    return paquete;
}

void cerrar_conexion(int fd) {
    if (close(fd) != 0) {
        log_error(logger, "[COMUNICACIONES] Se ha producido un error al cerrar la conexión. Socket: %d. Error: %s", fd, strerror(errno));
    } else {
        log_trace(logger, "[COMUNICACIONES] Se ha cerrado el socket %d", fd);
    }
}