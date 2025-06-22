#include "cpu.h"
#include "procesos.h"
#include <commons/collections/list.h>
#include <io.h>
#include <pthread.h>
#include <stdlib.h>
#include <utils/init.h>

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
            // TODO: Implementar funcion para reabrir el puerto de escucha en caso de que se haya cerrado. De esta forma obtendríamos más resiliencia ya que no sería necesario matar todo el proceso en caso de que se produzca un error en el socket
            free(argumentos);
            log_error_and_abort(logger, "Se cerró el socket escucha");
        }
    }
}

void crear_servidor_con_config_y_escuchar(char * config_asociada_al_puerto, void * (*manejador_conexion_inicial)(void *)) {
    int socket_escucha = crear_servidor_escucha_con_config(config_asociada_al_puerto, true);
    argumentos_escuchar_nuevas_conexiones* argumentos = malloc(sizeof(argumentos_escuchar_nuevas_conexiones));
    argumentos->socket_escucha = socket_escucha;
    argumentos->manejador_conexion_inicial = manejador_conexion_inicialS;

    pthread_t hilo;
    pthread_create(&hilo, NULL, escuchar_nuevas_conexiones, argumentos);
    log_trace(logger, "Joineando al primer hilo");
    pthread_detach(hilo);
}

void esperar_enter_para_continuar() {
    printf("Presioná Enter para iniciar el planificador de largo plazo: ");
    fflush(stdout);

    int c;
    do
        c = getchar();
    while ((c != EOF) && (c != '\n'));
}

int main(int argc, char * argv[]) {
    inicializar();
    init_planificadores();
    init_io();
    init_cpu();
    validar_argumentos(argc, argv);
    crear_servidor_con_config_y_escuchar("PUERTO_ESCUCHA_DISPATCH", manejar_conexion_inicial_cpu_dispatch);
    crear_servidor_con_config_y_escuchar("PUERTO_ESCUCHA_INTERRUPT", manejar_conexion_inicial_cpu_interrupt);
    crear_servidor_con_config_y_escuchar("PUERTO_ESCUCHA_IO", manejar_conexion_inicial_io);

    char * nombre_archivo_proceso_inicial = argv[1];
    uint32_t tamanio_proceso_inicial = atoi(argv[2]);

    esperar_enter_para_continuar();
    pcb_t * proceso_inicial = crear_proceso_nuevo(nombre_archivo_proceso_inicial, tamanio_proceso_inicial);

    // Utilizamos un semáforo para finalizar la ejecución del sistema cuando ya no existan procesos pendientes de ejecución
    sem_wait(&procesos_pendientes);
}