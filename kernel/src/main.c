#include <commons/collections/list.h>
#include <cpu.h>
#include <io.h>
#include <pthread.h>
#include <stdlib.h>
#include <utils/init.h>

int fd_conexiones_para_dispatch, fd_conexiones_para_interrupts;

t_list * io_fds;
// TODO: Armar TDAs para unificar las conexiones a los módulos de CPU
t_list * dispatch_fds;
t_list * interrupt_fds;
typedef struct {
    int socket_escucha;
    void * (*manejador_conexion_inicial)(void *);
} argumentos_escuchar_nuevas_conexiones;

void validar_argumentos(int argc, char * argv[]) {
    if (argc < 3) {
        log_error_and_abort(logger, "Kernel inicializado con cantiad inválida de argumentos. Se esperaban al menos el archivo del proceso inicial y el espacio ocupado en memoria");
    }
}

void * escuchar_nuevas_conexiones(void * _argumentos) {
    argumentos_escuchar_nuevas_conexiones * argumentos = (argumentos_escuchar_nuevas_conexiones *)_argumentos;
    while (true) {
        int socket_cliente = accept(argumentos->socket_escucha, NULL, NULL);
        if (socket_cliente != -1) {
            log_debug(logger, "Nueva conexion aceptada");
            pthread_t hilo_conexion_inicial;
            pthread_create(&hilo_conexion_inicial, NULL, argumentos->manejador_conexion_inicial, &socket_cliente);
            log_trace(logger, "Joineando al segundo hilo");
            pthread_join(hilo_conexion_inicial, NULL);
        } else {
            // TODO Ver si hay que abortar o solo matar al hilo
            log_error_and_abort(logger, "Se cerró el socket escucha");
        }
    }
}

void crear_servidor_con_config_y_escuchar(char * config_asociada_al_puerto, void * (*manejador_conexion_inicial)(void *)) {
    int socket_escucha = crear_servidor_escucha_con_config(config_asociada_al_puerto, true);
    argumentos_escuchar_nuevas_conexiones argumentos = {.socket_escucha = socket_escucha, .manejador_conexion_inicial = manejador_conexion_inicial};
    pthread_t hilo;
    pthread_create(&hilo, NULL, escuchar_nuevas_conexiones, &argumentos);
    log_trace(logger, "Joineando al primer hilo");
    pthread_join(&hilo, NULL);
}

void manejador(t_paquete * paquete) {
    switch (paquete->codigo_operacion) {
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

void inicializar_estructuras_conexion_con_modulos() {
    io_fds = list_create();
    dispatch_fds = list_create();
    interrupt_fds = list_create();
}

int main(int argc, char * argv[]) {
    inicializar();
    init_io();
    init_cpu();
    validar_argumentos(argc, argv);
    inicializar_estructuras_conexion_con_modulos();
    crear_servidor_con_config_y_escuchar("PUERTO_ESCUCHA_DISPATCH", manejar_conexion_inicial_cpu_dispatch);
    crear_servidor_con_config_y_escuchar("PUERTO_ESCUCHA_INTERRUPT", manejar_conexion_inicial_cpu_interrupt);
    crear_servidor_con_config_y_escuchar("PUERTO_ESCUCHA_IO", manejar_conexion_inicial_io);

    // sleep(15000);
    // pcb_t pcb = {.pid = 1};
    // usar_io(&pcb, "a", 10);

    while (1) {
    }
    //     verificar_nuevas_conexiones();
    //     atender_nuevos_mensajes_generico(io_fds);
    // }
}