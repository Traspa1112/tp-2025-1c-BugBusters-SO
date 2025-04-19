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

void atender_nuevos_mensajes(){
    //TODO: Implementar cuando tengamos definidos los protocolos.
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
        atender_nuevos_mensajes();
    }
}