#include "cpu.h"
#include "procesos.h"
#include <commons/collections/list.h>
#include <io.h>
#include <pthread.h>
#include <stdlib.h>
#include <utils/init.h>
#include <utils/locks.h>

void validar_argumentos(int argc, char * argv[]) {
    if (argc < 3) {
        log_error_and_abort(logger, "Kernel inicializado con cantiad inválida de argumentos. Se esperaban al menos el archivo del proceso inicial y el espacio ocupado en memoria");
    }
}

void esperar_enter_para_continuar() {
    printf("Presioná Enter para iniciar el planificador de largo plazo: \n");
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
    leer_configuracion_memoria();
    validar_argumentos(argc, argv);
    crear_servidor_con_config_y_escuchar("PUERTO_ESCUCHA_DISPATCH", manejar_conexion_inicial_cpu_dispatch);
    crear_servidor_con_config_y_escuchar("PUERTO_ESCUCHA_INTERRUPT", manejar_conexion_inicial_cpu_interrupt);
    crear_servidor_con_config_y_escuchar("PUERTO_ESCUCHA_IO", manejar_conexion_inicial_io);

    char * nombre_archivo_proceso_inicial = argv[1];
    uint32_t tamanio_proceso_inicial = atoi(argv[2]);

    esperar_enter_para_continuar();
    log_trace(logger, "[MAIN] Se recibió el archivo inicial [%s] con tamaño [%d] para ejecutar", nombre_archivo_proceso_inicial, tamanio_proceso_inicial);
    crear_proceso_nuevo(nombre_archivo_proceso_inicial, tamanio_proceso_inicial);

    // Utilizamos un semáforo para finalizar la ejecución del sistema cuando ya no existan procesos pendientes de ejecución
    sem_wait_or_error(&hay_procesos_pendientes);
    finalizar_sistema_io();
    finalizar_sistema_memoria();
    finalizar_sistema_cpu();

    return EXIT_SUCCESS;
}