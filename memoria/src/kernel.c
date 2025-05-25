#include <kernel.h>

void* manejar_kernel(void* client_socket_fd_ptr){
    int client_socket_fd = (int)(intptr_t)client_socket_fd_ptr;
    free(client_socket_fd_ptr);

    while(true){
        t_paquete* paquete = recibir_paquete(client_socket_fd);

        switch (paquete->codigo_operacion) {
            case NUEVO_PROCESO: {
                nuevo_proceso(paquete, client_socket_fd);
                break;
            }
            case DESTRUIR_PROCESO: {
                destruir_proceso(paquete, client_socket_fd);
                break;
            }
            case MEMORY_DUMP: {
                memory_dump_proceso(paquete, client_socket_fd);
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


void nuevo_proceso(t_paquete* paquete, int client_socket_fd){
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t tamanio = buffer_read_uint32(paquete->buffer);
    enum codigo_operacion codigo_operacion = paquete->codigo_operacion;
    destruir_paquete(paquete);

    enviar_paquete_confirmacion(client_socket_fd, codigo_operacion);
    destruir_paquete(paquete);

    // TODO: Crear el proceso

    log_info(logger, "## PID: %d - Proceso Creado - Tamaño: %d", pid, tamanio);
}

void destruir_proceso(t_paquete* paquete, int client_socket_fd){
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    enum codigo_operacion codigo_operacion = paquete->codigo_operacion;
    destruir_paquete(paquete);
    
    enviar_paquete_confirmacion(client_socket_fd, codigo_operacion);

    // TODO: Destruir el proceso

    log_info(logger, "## PID: %d - Proceso Destruido - Métricas - Acc.T.Pag: <ATP>; Inst.Sol.: <Inst.Sol.>; SWAP: <SWAP>; Mem.Prin.: <Mem.Prin.>; Lec.Mem.: <Lec.Mem.>; Esc.Mem.: <Esc.Mem.>", pid);    
}

void memory_dump_proceso(t_paquete* paquete, int client_socket_fd){
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    enum codigo_operacion codigo_operacion = paquete->codigo_operacion;
    destruir_paquete(paquete);

    enviar_paquete_confirmacion(client_socket_fd, codigo_operacion);

    // TODO: Generar memory dump proceso

    log_info(logger, "## PID: %d - Memory Dump solicitado", pid);
}