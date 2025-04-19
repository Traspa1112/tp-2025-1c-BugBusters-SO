#include <utils/init.h>

#define NOMBRE_ARCHIVO_CONFIG "config.cfg"

#define KEY_LOG_LEVEL "LOG_LEVEL"
#define KEY_NOMBRE_MODULO "NOMBRE_MODULO"

t_log *logger;
t_config *config;
char *nivel_log, *nombre_modulo;
int conexion;


t_config *iniciar_config(void) {
    t_config *nuevo_config = config_create(NOMBRE_ARCHIVO_CONFIG);

    if (nuevo_config == NULL) {
        // TODO: Ver cómo loguear esto porque todavía no está inicializado el logger
        // log_error(logger, "Error obteniendo las configuraciones de %s", NOMBRE_ARCHIVO_CONFIG);
        abort();
    }

    return nuevo_config;
}

void inicializar() {
    config = iniciar_config();
    nivel_log = config_get_string_value(config, KEY_LOG_LEVEL);
    nombre_modulo = config_get_string_value(config, KEY_NOMBRE_MODULO);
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

void log_error_and_abort(t_log * logger, const char * message_template, ...){
    va_list arguments;
    va_start(arguments, message_template);
    log_error(logger, message_template, arguments);
    va_end(arguments); //TODO: Revisar si debería quedar al final a pesar de no tener sentido por el abort.
    abort();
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
        log_error_and_abort(logger, "%s", gai_strerror(err));
    }

    int socket_cliente = 0;

    socket_cliente = socket(server_info->ai_family,
                            server_info->ai_socktype,
                            server_info->ai_protocol);

    if (connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) < 0){
        log_error_and_abort(logger, "Error estableciendo la conexion: %s", strerror(errno));
    }

    freeaddrinfo(server_info);

    return socket_cliente;
}

int crear_servidor_escucha(char * puerto, bool bloqueante){
    struct addrinfo hints, *server_info;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int err = getaddrinfo(NULL, puerto, &hints, &server_info);
    if(err != 0){
        log_error_and_abort(logger, "%s", gai_strerror(err));
    }

    int fd_escucha = socket(
        server_info->ai_family,
        server_info->ai_socktype,
        server_info->ai_protocol
    );

    if(fd_escucha < 0){
        log_error_and_abort(logger, "Error obteniendo un socket de escucha para el puerto %s", puerto);
    }

    //Aprovecho el "lazy evaluation" del if para que sólo ejecute la syscall fcntl en caso de que el socket sea no bloqueante
    if(!bloqueante && fcntl(fd_escucha, F_SETFL, O_NONBLOCK) < 0){
       //Si devuelve negativo, se produjo un error. Lo logueo y finalizo el programa
        log_error_and_abort(logger, "Error haciendo el socket de escucha no bloqueante: %s", strerror(errno));
    }

    if(setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int)) < 0){
        log_error_and_abort(logger, "Error configurando el socket de escucha: %s.", strerror(errno));
    }

    if(bind(fd_escucha, server_info->ai_addr, server_info->ai_addrlen) < 0){
        log_error_and_abort(logger, "Error bindeando el socket de escucha: %s.", strerror(errno));
    }

    if(listen(fd_escucha, SOMAXCONN) < 0){
        log_error_and_abort(logger, "Error ejecutando listen en el socket de escucha: %s.", strerror(errno));
    }

    freeaddrinfo(server_info);

    return fd_escucha;
}

int crear_servidor_escucha_con_config(char * config_asociada_al_puerto, bool bloqueante){
    if(config_has_property(config, config_asociada_al_puerto)){
        return crear_servidor_escucha(config_get_string_value(config, config_asociada_al_puerto), bloqueante);
    }

    log_error_and_abort(logger, "La configuracion [%s] es requerida", config_asociada_al_puerto);
    return 0; // Es para que retorne algo <3
}