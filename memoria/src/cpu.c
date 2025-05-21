#include <cpu.h>

void* manejar_cpu(void* client_socket_fd_ptr){
    int client_socket_fd = (int)(intptr_t)client_socket_fd_ptr;
    free(client_socket_fd_ptr);

    while(true){
        t_paquete* paquete = recibir_paquete(client_socket_fd);

        switch (paquete->codigo_operacion) {
            case OBTENER_INSTRUCCION: {
                obtener_instruccion(paquete, client_socket_fd);
                break;
            }
            case ESCRITURA_LECTURA_USUARIO: {
                escritura_lectura_usuario(paquete, client_socket_fd);
                break;
            }
            default: {
                log_warning(logger, "Codigo de operacion desconocido %d", paquete->codigo_operacion);
            }
        }

        destruir_paquete(paquete);
    }

    close(client_socket_fd);
    return NULL;
}

void obtener_instruccion(t_paquete* paquete, int client_socket_fd){
    uint32_t pid = buffer_read_uint32(paquete->buffer);

    enviar_paquete_confirmacion(client_socket_fd);

    // TODO: Obtener la siguiente instrucción

    log_info(logger, "## PID: %d - Obtener instrucción: <PC> - Instrucción: <INSTRUCCIÓN> <...ARGS>", pid);    
}

void escritura_lectura_usuario(t_paquete* paquete, int client_socket_fd){
    uint32_t pid = buffer_read_uint32(paquete->buffer);

    enviar_paquete_confirmacion(client_socket_fd);

    // TODO: Lectura escritura de espacio del usuario

    log_info(logger, "## PID: %d - <Escritura/Lectura> - Dir. Física: <DIRECCIÓN_FÍSICA> - Tamaño: <TAMAÑO>", pid);
}