#include <cpu.h>

#define LINEA_MAXIMA 256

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
    uint32_t pc = buffer_read_uint32(paquete->buffer);

    destruir_paquete(paquete);

    char path[256];
    snprintf(path, sizeof(path), "%s/%d.txt", memconfig.direccion_carpeta_instrucciones, pid);

    if(!existe_archivo(path)){
        return;
    }

    FILE* archivo = fopen(path, "r");
    fseek(archivo, 0, SEEK_END);
    long buffer_size = ftell(archivo);
    rewind(archivo);

    t_buffer* buffer = buffer_create((uint32_t)buffer_size);

    char linea[LINEA_MAXIMA];
    int linea_actual = 0;

    while(fgets(linea, sizeof(linea), archivo)){
        linea_actual++;
        linea[strcspn(linea, "\n")] = '\0';

        if(linea_actual == pc){
            buffer_add_string(buffer, linea);
            log_info(logger, "## PID: %d - Obtener instrucción: %d - Instrucción: %s", pid, pc, linea);
            break;
        }
    }

    txt_close_file(archivo);

    t_paquete* paquete_respuesta = crear_paquete(OBTENER_INSTRUCCION, buffer);
    ssize_t bytes_enviados = enviar_paquete(client_socket_fd, paquete_respuesta, 0);
    
    if (bytes_enviados <= 0) {
        log_error(logger, "Error al enviar respuesta al modulo solicitante");
    }

    destruir_paquete(paquete_respuesta);
}

void escritura_lectura_usuario(t_paquete* paquete, int client_socket_fd){
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    enum codigo_operacion codigo_operacion = paquete->codigo_operacion;
    destruir_paquete(paquete);

    enviar_paquete_confirmacion(client_socket_fd, codigo_operacion);

    // TODO: Lectura escritura de espacio del usuario

    log_info(logger, "## PID: %d - <Escritura/Lectura> - Dir. Física: <DIRECCIÓN_FÍSICA> - Tamaño: <TAMAÑO>", pid);
}