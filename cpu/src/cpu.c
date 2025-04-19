#include "cpu.h"
#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <commons/error.h>

#define KEY_IP_MEMORIA "IP_MEMORIA"
#define KEY_PUERTO_MEMORIA "PUERTO_MEMORIA"
#define KEY_IP_KERNEL "IP_KERNEL"
#define KEY_PUERTO_KERNEL_DISPATCH "PUERTO_KERNEL_DISPATCH"
#define KEY_PUERTO_KERNEL_INTERRUPT "PUERTO_KERNEL_INTERRUPT"

bool es_identificador_valido(int id_cpu) {
    /* Keeping it in 0 .. 99 range for simplicity */
    return id_cpu >= 0 && id_cpu < 100;
}

static bool es_configuracion_memoria_valida(const t_config* config) {
    if(config == NULL) {
        return false;
    }

    bool tiene_ip = config_has_property((t_config *) config, KEY_IP_MEMORIA);
    bool tiene_puerto = config_has_property((t_config *) config, KEY_PUERTO_MEMORIA);

    return tiene_ip && tiene_puerto;
}

static bool es_puerto_valido(int port) {
    return port > 0 && port < 65535;
}

static bool es_configuracion_kernel_valida(const t_config* config) {
    if(config == NULL) {
        return false;
    }

    bool tiene_ip = config_has_property((t_config *) config, KEY_IP_KERNEL);
    if(!tiene_ip) {
        return false;
    }

    bool tiene_puerto_dispatch = config_has_property((t_config *) config, KEY_PUERTO_KERNEL_DISPATCH);
    bool tiene_puerto_interrupciones = config_has_property((t_config *) config, KEY_PUERTO_KERNEL_INTERRUPT);
    if(!tiene_puerto_dispatch || !tiene_puerto_interrupciones) {
        return false;
    }

    int puerto_dispatch = config_get_int_value((t_config *) config, KEY_PUERTO_KERNEL_DISPATCH);
    int puerto_interrupt = config_get_int_value((t_config *) config, KEY_PUERTO_KERNEL_INTERRUPT);

    if(!es_puerto_valido(puerto_dispatch)) {
        return false;
    }

    if (!es_puerto_valido(puerto_interrupt)) {
        return false;
    }

    if(puerto_dispatch == puerto_interrupt) {
        return false;
    }

    return true;
}

static bool es_configuracion_valida(const t_config* config) {
    if(config == NULL) {
        return false;
    }

    if(!es_configuracion_memoria_valida((t_config *) config)) {
        return false;
    }

    if(!es_configuracion_kernel_valida((t_config *) config)) {
        return false;
    }

    return true;
}

static int crear_socket(const char* ip_servidor, const char *const puerto)
{
    struct addrinfo hints, *server_info;

    /*  Conexión a memoria */
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    int err = getaddrinfo(ip_servidor, puerto, &hints, &server_info);
    if (err != 0)
    {
        error_show("Error al obtener información del servidor. [IP:Puerto]=%s:%s", ip_servidor, puerto);
        return -1;
    }

    int fd = socket(server_info->ai_family,
                        server_info->ai_socktype,
                        server_info->ai_protocol);

    err = connect(fd, server_info->ai_addr, server_info->ai_addrlen);

    /* Release resources */
    freeaddrinfo(server_info);
    if (err < 0)
    {
        error_show("Error al conectar con el servidor. [IP:Puerto]=%s:%s", ip_servidor, puerto);
        return err;
    }

    return fd;
}

static int liberar_socket(int fd)
{
    return close(fd);
}

static int crear_socket_memoria(const t_config *config)
{
    char* ip = config_get_string_value((t_config *) config, KEY_IP_MEMORIA);
    char* puerto = config_get_string_value((t_config *) config, KEY_PUERTO_MEMORIA);

    return crear_socket(ip, puerto);
}

static void liberar_socket_memoria(int fd, const t_log* logger) 
{
    log_trace((t_log *) logger, "Memoria - Liberando conexión. FD: %d", fd);
    liberar_socket(fd);
}

static int crear_socket_kernel_dispatch(const t_config *config)
{
    char* ip = config_get_string_value((t_config *) config, KEY_IP_KERNEL);
    char* puerto = config_get_string_value((t_config *) config, KEY_PUERTO_KERNEL_DISPATCH);

    return crear_socket(ip, puerto);
}

static void liberar_socket_kernel_dispatch(int fd, const t_log* logger) 
{
    log_trace((t_log *) logger, "Kernel - Liberando conexión de dispatch. FD: %d", fd);
    liberar_socket(fd);
}

static int crear_socket_kernel_interrupt(const t_config *config)
{
    char* ip = config_get_string_value((t_config *) config, KEY_IP_KERNEL);
    char* puerto = config_get_string_value((t_config *) config, KEY_PUERTO_KERNEL_DISPATCH);

    return crear_socket(ip, puerto);
}

static void liberar_socket_kernel_interrupt(int fd, const t_log* logger) 
{
    log_trace((t_log *) logger, "Kernel - Liberando conexión de interrupción. FD: %d", fd);
    liberar_socket(fd);
}

static bool realizar_handshake_kernel(int fd, int id_cpu) {
    // TODO hacer el handshake
    return true;
}

int correr_cpu(int id, const t_config* config, const t_log* logger) 
{
    // Validar parametros
    if(!es_identificador_valido(id)) {
        return -1;
    }

    // Validar configuracion
    if(!es_configuracion_valida(config)) {
        return -1;
    }

    // Validar que el logger exista
    if(logger == NULL) {
        return -1;
    }

    // crear sockets
    int fd_memoria, fd_kernel_dispatch, fd_kernel_interrupt;

    fd_memoria = crear_socket_memoria(config);
    if(fd_memoria < 0) {
        return -1;
    }
    log_debug((t_log *) logger, "Memoria - conexión establecida. FD: %d", fd_memoria);

    fd_kernel_dispatch = crear_socket_kernel_dispatch(config);
    if(fd_kernel_dispatch < 0) {
        liberar_socket_memoria(fd_memoria, logger);
    
        return -1;
    }
    log_debug((t_log *) logger, "Kernel - conexión al puerto de dispatch establecido. FD: %d", fd_kernel_dispatch);

    fd_kernel_interrupt = crear_socket_kernel_interrupt(config);
    if(fd_kernel_interrupt < 0) {
        liberar_socket_memoria(fd_memoria, logger);
        liberar_socket_kernel_dispatch(fd_kernel_dispatch, logger);

        return -1;
    }
    log_debug((t_log *) logger, "Kernel - conexión al puerto de interrupción establecido. FD: %d", fd_kernel_interrupt);

    if(!realizar_handshake_kernel(fd_kernel_dispatch, id)) {
        log_debug((t_log *) logger, "Kernel - Falló el handshake");
        return -1;
    }

    log_debug((t_log *) logger, "Kernel - Handshake exitoso");

    for( ; ; ) { 
        // TODO: Procesar mensajes
    }
    
    // Cerrar conexión a la memoria
    liberar_socket_memoria(fd_memoria, logger);

    // Cerrar conexión al kernel (x2)
    liberar_socket_kernel_interrupt(fd_kernel_interrupt, logger);

    liberar_socket_kernel_dispatch(fd_kernel_dispatch, logger);

    return 0;
}