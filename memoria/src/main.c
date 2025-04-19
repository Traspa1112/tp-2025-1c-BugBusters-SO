#include <memoria.h>

int main(int argc, char* argv[]) {
    inicializar();
    cargar_configuraciones();

    struct addrinfo* server_info = crear_direccion(NULL, memconfig.puerto_memoria);
    int server_socket_fd = crear_socket(server_info);

    if(server_socket_fd == -1){
        log_error(logger, "Error al inicializar el socket de server");
        exit(EXIT_FAILURE);
    }
    
    int err = bind(server_socket_fd, server_info->ai_addr, server_info->ai_addrlen);
    
    free(server_info);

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
    liberar();

    // Conexión de Kernel: “## Kernel Conectado - FD del socket: <FD_DEL_SOCKET>” 
    // Creación de Proceso: “## PID: <PID> - Proceso Creado - Tamaño: <TAMAÑO>”
    // Destrucción de Proceso: “## PID: <PID> - Proceso Destruido - Métricas - Acc.T.Pag: <ATP>; Inst.Sol.: <Inst.Sol.>; SWAP: <SWAP>; Mem.Prin.: <Mem.Prin.>; Lec.Mem.: <Lec.Mem.>; Esc.Mem.: <Esc.Mem.>”
    // Obtener instrucción: “## PID: <PID> - Obtener instrucción: <PC> - Instrucción: <INSTRUCCIÓN> <...ARGS>”
    // Escritura / lectura en espacio de usuario: “## PID: <PID> - <Escritura/Lectura> - Dir. Física: <DIRECCIÓN_FÍSICA> - Tamaño: <TAMAÑO>”
    // Memory Dump: “## PID: <PID> - Memory Dump solicitado”

    return 0;
}