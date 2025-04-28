#include <stdlib.h>
#include <utils/init.h>
#include <commons/collections/list.h>

int fd_conexiones_para_dispatch, fd_conexiones_para_interrupts, fd_conexiones_io;

t_list * io_fds;
//TODO: Armar TDAs para unificar las conexiones a los módulos de CPU
t_list * dispatch_fds;
t_list * interrupt_fds;

void validar_argumentos(int argc, char* argv[]){
    if(argc < 3){
        log_error_and_abort(logger, "Kernel inicializado con cantiad inválida de argumentos. Se esperaban al menos el archivo del proceso inicial y el espacio ocupado en memoria");
    }
}

void inicializar_puertos_escucha(){  
    fd_conexiones_para_dispatch = crear_servidor_escucha_con_config("PUERTO_ESCUCHA_DISPATCH", false);
    fd_conexiones_para_interrupts = crear_servidor_escucha_con_config("PUERTO_ESCUCHA_INTERRUPT", false);
    fd_conexiones_io = crear_servidor_escucha_con_config("PUERTO_ESCUCHA_IO", false);
}

void manejador(t_paquete * paquete) {
    switch(paquete->codigo_operacion) {
        case CONEXION_IO: {
            uint32_t nombre_length;
            char * nombre = buffer_read_string(paquete->buffer, &nombre_length);
            log_info(logger, "Dispositivo IO conectado: %s", nombre);
            free(nombre);
            break;
        }
        default:
            log_warning(logger, "Codigo de operacion desconocido %d", paquete->codigo_operacion);
    }
}

void atender_nuevos_mensajes_generico(t_list* fds) {
    for (int i = 0; i < list_size(fds); i++) {
        int* socket = list_get(fds, i);

        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(*socket, &readfds);

        if (select(*socket + 1, &readfds, NULL, NULL, NULL) > 0) {
            t_paquete* paquete = malloc(sizeof(t_paquete));
            paquete->buffer = malloc(sizeof(t_buffer));

            size_t bytes = recv(*socket, &(paquete->codigo_operacion), sizeof(enum codigo_operacion), MSG_WAITALL);
            if (bytes <= 0) {
                log_error(logger, "Error o conexion cerrada");
                list_remove(fds, i);
                close(*socket);
                free(socket);
                free(paquete->buffer);
                free(paquete);
                i--;
                continue;
            }

            bytes = recv(*socket, &(paquete->buffer->size), sizeof(uint32_t), MSG_WAITALL);
            if (bytes <= 0) {
                log_error(logger, "Error recibiendo tamaño del buffer");
                free(paquete->buffer);
                free(paquete);
                continue;
            }

            paquete->buffer->stream = malloc(paquete->buffer->size);
            paquete->buffer->offset = 0;
            bytes = recv(*socket, paquete->buffer->stream, paquete->buffer->size, MSG_WAITALL);
            if (bytes <= 0) {
                log_error(logger, "Error recibiendo contenido del buffer");
                free(paquete->buffer->stream);
                free(paquete->buffer);
                free(paquete);
                continue;
            }

            manejador(paquete);

            free(paquete->buffer->stream);
            free(paquete->buffer);
            free(paquete);
        }
    }
}

void aceptar_y_guardar_conexion_si_existe(int fd_escucha, t_list * lista){
    int * socket_cliente = malloc(sizeof(int));
    if(socket_cliente == NULL){
        log_error_and_abort(logger, "Error al obtener memoria para crear una nueva conexion");
    }
    *socket_cliente = accept(fd_escucha, NULL, NULL);
    if(*socket_cliente != -1){
        log_debug(logger, "Nueva conexion aceptada.");
        list_add(lista, socket_cliente);
    } else {
        free(socket_cliente);
    }
}

void verificar_nuevas_conexiones(){
    aceptar_y_guardar_conexion_si_existe(fd_conexiones_io, io_fds);
    aceptar_y_guardar_conexion_si_existe(fd_conexiones_para_dispatch, dispatch_fds);
    aceptar_y_guardar_conexion_si_existe(fd_conexiones_para_interrupts, interrupt_fds);
}

void inicializar_estructuras_conexion_con_modulos(){
    io_fds = list_create();
    dispatch_fds = list_create();
    interrupt_fds = list_create();
}

int main(int argc, char* argv[]) {
    inicializar();
    validar_argumentos(argc, argv);
    inicializar_puertos_escucha();
    inicializar_estructuras_conexion_con_modulos();

    while(1){
        verificar_nuevas_conexiones();
        atender_nuevos_mensajes_generico(io_fds);
    }
}