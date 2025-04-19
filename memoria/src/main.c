#include <utils/hello.h>
#include <commons/string.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/init.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <pthread.h>

extern t_log *logger;
extern t_config *config;

typedef struct  {
    int puerto_memoria;             // Puerto al cual otros módulos se deberán conectar con la memoria
    int tamanio_memoria;            // Tamaño expresado en bytes del espacio de usuario de la memoria.
    int tamanio_pagina;             // Tamaño de las páginas en bytes.
    int entradas_por_tabla;         // Cantidad de entradas de cada tabla de páginas.
    int cantidad_niveles;           // Cantidad de niveles de tablas de páginas
    int retardo_memoria;            // Tiempo en milisegundos que deberá esperarse antes de responder una petición de memoria
    char *direccion_archivo_swap;   // Path donde se encuentra el archivo de swapfile.bin
    int retardo_swap;               // Tiempo en milisegundos que deberá esperarse antes de responder una petición de SWAP
    char *log_level;                // Nivel de detalle máximo a mostrar. Compatible con log_level_from_string()
    char *direccion_carpeta_dump;   // Path donde se almacenarán los archivos de DUMP
} t_memconfig;

t_memconfig memconfig;

void cargar_configuraciones(void);
struct addrinfo* crear_direccion(char* ip, int puerto);
int crear_socket(struct addrinfo* server_info);
void* recibir_mensajes(void* socket_desc);
void escuchar_sockets_clientes(int server_socket_fd);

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

        log_trace(logger, "## Kernel Conectado - FD del socket: %d", client_socket_fd);

        int* pclient_fd = malloc(sizeof(int));
        *pclient_fd = client_socket_fd;

        pthread_t thread_id;
        pthread_create(&thread_id, NULL, recibir_mensajes, pclient_fd);
        pthread_detach(thread_id);
    }
}

int main(int argc, char* argv[]) {
    saludar("memoria");

    inicializar();
    cargar_configuraciones();

    struct addrinfo* server_info = crear_direccion(NULL, memconfig.puerto_memoria);
    int server_socket_fd = crear_socket(server_info);

    if(server_socket_fd == -1){
        log_error(logger, "Error al inicializar el socket de server");
        exit(EXIT_FAILURE);
    }
    
    int err = bind(server_socket_fd, server_info->ai_addr, server_info->ai_addrlen);

    if(err != 0){
        log_error(logger, "Error al bindear el puerto indicado para la memoria");
        close(server_socket_fd);
        exit(EXIT_FAILURE);
    }

    err = listen(server_socket_fd, SOMAXCONN);

    if(err != 0){
        log_error(logger, "Error al comenzar a escuchar el puerto indicado");
        close(server_socket_fd);
        exit(EXIT_FAILURE);
    }

    escuchar_sockets_clientes(server_socket_fd);

    shutdown(server_socket_fd, SHUT_RDWR);

    // Conexión de Kernel: “## Kernel Conectado - FD del socket: <FD_DEL_SOCKET>” 
    // Creación de Proceso: “## PID: <PID> - Proceso Creado - Tamaño: <TAMAÑO>”
    // Destrucción de Proceso: “## PID: <PID> - Proceso Destruido - Métricas - Acc.T.Pag: <ATP>; Inst.Sol.: <Inst.Sol.>; SWAP: <SWAP>; Mem.Prin.: <Mem.Prin.>; Lec.Mem.: <Lec.Mem.>; Esc.Mem.: <Esc.Mem.>”
    // Obtener instrucción: “## PID: <PID> - Obtener instrucción: <PC> - Instrucción: <INSTRUCCIÓN> <...ARGS>”
    // Escritura / lectura en espacio de usuario: “## PID: <PID> - <Escritura/Lectura> - Dir. Física: <DIRECCIÓN_FÍSICA> - Tamaño: <TAMAÑO>”
    // Memory Dump: “## PID: <PID> - Memory Dump solicitado”

    return 0;
}