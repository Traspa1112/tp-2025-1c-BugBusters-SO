#include <utils/comunicaciones.h>
#include <errno.h>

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

    if (connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) < 0) {
        log_error_and_abort(logger, "Error estableciendo la conexion: %s", strerror(errno));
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
        log_error_and_abort(logger, "Error obteniendo un socket de escucha para el puerto %s", puerto);
    }

    // Aprovecho el "lazy evaluation" del if para que sólo ejecute la syscall fcntl en caso de que el socket sea no bloqueante
    if (!bloqueante && fcntl(fd_escucha, F_SETFL, O_NONBLOCK) < 0) {
        // Si devuelve negativo, se produjo un error. Lo logueo y finalizo el programa
        log_error_and_abort(logger, "Error haciendo el socket de escucha no bloqueante: %s", strerror(errno));
    }

    if (setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int)) < 0) {
        log_error_and_abort(logger, "Error configurando el socket de escucha: %s.", strerror(errno));
    }

    if (bind(fd_escucha, server_info->ai_addr, server_info->ai_addrlen) < 0) {
        log_error_and_abort(logger, "Error bindeando el socket de escucha: %s.", strerror(errno));
    }

    if (listen(fd_escucha, SOMAXCONN) < 0) {
        log_error_and_abort(logger, "Error ejecutando listen en el socket de escucha: %s.", strerror(errno));
    }

    freeaddrinfo(server_info);

    return fd_escucha;
}

int crear_servidor_escucha_con_config(char * config_asociada_al_puerto, bool bloqueante) {
    if (config_has_property(config, config_asociada_al_puerto)) {
        return crear_servidor_escucha(config_get_string_value(config, config_asociada_al_puerto), bloqueante);
    }

    log_error_and_abort(logger, "La configuracion [%s] es requerida", config_asociada_al_puerto);
    return 0; // Es para que retorne algo <3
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
        log_error(logger, "Error o conexion cerrada");
        return 0;
    }
    return operacion;
}

// TODO: La función se encuentra deprecada. Eliminar cuando ya no se use
char * recibir_string(int socket) {
    uint32_t largo_string;
    // TODO Ver si usamos un sizeof del uint o de la variable por si cambiamos el tipo de dato
    size_t bytes = recv(socket, &largo_string, sizeof(uint32_t), MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el largo del string");
    }
    char * string = malloc(largo_string);
    bytes = recv(socket, &string, largo_string, MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el string");
    }
    return string;
}

t_paquete * crear_paquete(enum codigo_operacion codigo_operacion, t_buffer * buffer) {
    t_paquete * paquete = malloc(sizeof(t_paquete));
    if (paquete == NULL) {
        log_error_and_abort(logger, "No hay memoria suficiente para crear el paquete");
    }
    paquete->codigo_operacion = codigo_operacion;
    paquete->buffer = buffer;
    return paquete;
}

void destruir_paquete(t_paquete * paquete) {
    buffer_destroy(paquete->buffer);
    free(paquete);
}

ssize_t enviar_paquete(int socket, t_paquete * paquete, int flags) {
    // Codigo Operación + tamaño buffer + buffer
    uint32_t tamanio_a_enviar = sizeof(uint16_t) + sizeof(uint32_t) + paquete->buffer->size;
    void * a_enviar = malloc(tamanio_a_enviar);
    if (a_enviar == NULL) {
        log_error_and_abort(logger, "No hay memoria suficiente para crear el stream a enviar");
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
        log_error_and_abort(logger, "No hay memoria suficiente para crear el paquete");
    }

    paquete->codigo_operacion = recibir_codigo_operacion(socket);
    uint32_t tamanio_buffer;
    ssize_t bytes_recibidos = recv(socket, &tamanio_buffer, sizeof(uint32_t), MSG_WAITALL);
    if (bytes_recibidos <= 0) {
        // Acá no se puede usar `destruir_paquete` porque todavía no se inicializó el buffer
        free(paquete);
        return NULL;
    }

    paquete->buffer = buffer_create(tamanio_buffer);
    bytes_recibidos = recv(socket, paquete->buffer->stream, tamanio_buffer, MSG_WAITALL);
    if (bytes_recibidos != tamanio_buffer) {
        destruir_paquete(paquete);
        return NULL;
    }

    return paquete;
}