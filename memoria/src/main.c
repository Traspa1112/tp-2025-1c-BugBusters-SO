#include <commons/string.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/init.h>
#include <utils/comunicaciones.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <pthread.h>

typedef struct {
    uint32_t pid;
    uint32_t tiempo;
} t_operacion;

int iniciar_servidor();
void finalizar_servidor(int server_socket_fd);
void* escuchar_y_aceptar_nuevas_conexiones(void* server_socket_fd_ptr);
void* manejar_paquetes(void* server_socket_fd_ptr);
void nuevo_proceso(t_paquete * paquete);
void destruir_proceso(t_paquete * paquete);
void obtener_instruccion(t_paquete * paquete);
void escritura_lectura_usuario(t_paquete * paquete);
void memory_dump(t_paquete * paquete);

int iniciar_servidor(){
    int server_socket_fd = crear_servidor_escucha_con_config("PUERTO_ESCUCHA", false);

    pthread_t hilo;
    
    if(pthread_create(&hilo, NULL, escuchar_y_aceptar_nuevas_conexiones, &server_socket_fd) != 0){
        log_error_and_abort(logger, "Error al inicializacion de escucha de nuevas conexiones");
        return 1;
    }

    log_trace(logger, "Memoria: Iniciando escucha de conexiones nuevas");
    
    if(pthread_join(hilo, NULL) != 0){
        log_error_and_abort(logger, "Error al inicializacion de escucha de nuevas conexiones");
        return 1;
    }

    return server_socket_fd;
}

void finalizar_servidor(int server_socket_fd){
    shutdown(server_socket_fd, SHUT_RDWR);
    liberar();
}

void* escuchar_y_aceptar_nuevas_conexiones(void* server_socket_fd_ptr){
    int server_socket_fd = *(int*)server_socket_fd_ptr;
    free(server_socket_fd_ptr);
    
    while(true){
        struct sockaddr_in client_addr;
        socklen_t client_addr_len = sizeof(client_addr);
        int client_socket_fd = accept(server_socket_fd, (struct sockaddr*)&client_addr, &client_addr_len);

        if(client_socket_fd == -1){
            log_error(logger, "Error al inicializar el socket de cliente");
            continue;
        }

        int* client_socket_fd_ptr = malloc(sizeof(int));
        *client_socket_fd_ptr = client_socket_fd;

        pthread_t thread_id;
        pthread_create(&thread_id, NULL, (void*) manejar_paquetes, client_socket_fd_ptr);
        pthread_detach(thread_id);
    }
}


void* manejar_paquetes(void* client_socket_fd_ptr) {
    int client_socket_fd = *(int*)client_socket_fd_ptr;
    free(client_socket_fd_ptr);

    while(true){
        t_paquete * paquete = recibir_paquete(client_socket_fd);
    
        switch (paquete->codigo_operacion) {
            case CONEXION_KERNEL: {
                log_info(logger, "## Kernel Conectado - FD del socket: %d", client_socket_fd);
                break;
            }
            case NUEVO_PROCESO: {
                nuevo_proceso(paquete);
                break;
            }
            case DESTRUIR_PROCESO: {
                destruir_proceso(paquete);
                break;
            }
            case OBTENER_INSTRUCCION: {
                obtener_instruccion(paquete);
                break;
            }
            case ESCRITURA_LECTURA_USUARIO: {
                escritura_lectura_usuario(paquete);
                break;
            }
            case MEMORY_DUMP: {
                memory_dump(paquete);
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


void nuevo_proceso(t_paquete * paquete){
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t tamanio = buffer_read_uint32(paquete->buffer);

    log_info(logger, "## PID: %d - Proceso Creado - Tamaño: %d", pid, tamanio);
}

void destruir_proceso(t_paquete * paquete){
    uint32_t pid = buffer_read_uint32(paquete->buffer);

    log_info(logger, "## PID: %d - Proceso Destruido - Métricas - Acc.T.Pag: <ATP>; Inst.Sol.: <Inst.Sol.>; SWAP: <SWAP>; Mem.Prin.: <Mem.Prin.>; Lec.Mem.: <Lec.Mem.>; Esc.Mem.: <Esc.Mem.>", pid);    
}

void obtener_instruccion(t_paquete * paquete){
    uint32_t pid = buffer_read_uint32(paquete->buffer);

    log_info(logger, "## PID: %d - Obtener instrucción: <PC> - Instrucción: <INSTRUCCIÓN> <...ARGS>", pid);    
}

void escritura_lectura_usuario(t_paquete * paquete){
    uint32_t pid = buffer_read_uint32(paquete->buffer);

    log_info(logger, "## PID: %d - <Escritura/Lectura> - Dir. Física: <DIRECCIÓN_FÍSICA> - Tamaño: <TAMAÑO>", pid);
}

void memory_dump(t_paquete * paquete){
    uint32_t pid = buffer_read_uint32(paquete->buffer);

    log_info(logger, "## PID: %d - Memory Dump solicitado", pid);
}

int main(int argc, char* argv[]) {
    inicializar();

    int server_socket_fd = iniciar_servidor();
    finalizar_servidor(server_socket_fd);

    while(true){}

    return EXIT_SUCCESS;
}