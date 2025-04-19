#include <utils/init.h>

t_log *logger;
t_config *config;
char *nivel_log, *nombre_modulo;
int conexion;

t_config *iniciar_config(void) {
    char *config_file = "config";
    t_config *nuevo_config = config_create(config_file);

    if (nuevo_config == NULL) {
        // TODO: Ver cómo loguear esto porque todavía no está inicializado el logger
        // log_error(logger, "Error obteniendo las configuraciones de %s", config_file);
        abort();
    }

    return nuevo_config;
}

void inicializar() {
    config = iniciar_config();
    nivel_log = config_get_string_value(config, "LOG_LEVEL");
    nombre_modulo = config_get_string_value(config, "NOMBRE_MODULO");
    char *nombre_logger = malloc(strlen(nombre_modulo) + 1 + 4);

    sprintf(nombre_logger, "%s.log", nombre_modulo);
    logger = log_create(nombre_logger, nombre_modulo, true, log_level_from_string(nivel_log));
    free(nombre_logger);
}

void liberar_conexion(int socket_cliente) {
    close(socket_cliente);
}

void liberar() {
    log_destroy(logger);
    config_destroy(config);
    liberar_conexion(conexion);
}

int crear_conexion(char *ip, char *puerto) {
    struct addrinfo hints;
    struct addrinfo *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int err = getaddrinfo(ip, puerto, &hints, &server_info);

    if (err != 0) {
        log_error(logger, "%s", gai_strerror(err));
        abort();
    }

    int socket_cliente = 0;

    socket_cliente = socket(server_info->ai_family,
                            server_info->ai_socktype,
                            server_info->ai_protocol);

    err = connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);

    if (err != 0) {
        log_error(logger, "Connect failed: %s. Error code: %d", strerror(errno), err);
        abort();
    }

    freeaddrinfo(server_info);

    return socket_cliente;
}
