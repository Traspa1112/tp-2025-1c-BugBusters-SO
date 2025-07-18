#include <commons/config.h>
#include <inicializaciones.h>
#include <kernel.h>
#include <memoria_fisica.h>
#include <stdlib.h>
#include <string.h>
#include <tlb.h>
#include <utils/locks.h>
#include <utils/logs.h>

void validar_argumentos(int argc, char * argv[]) {
    if (argc < 2) {
        log_error_and_abort(logger, "[CPU-MAIN] CPU inicializado con cantiad inválida de argumentos. Se esperaba el identificador de la instancia.");
    }
}

void inicializar_conexiones_kernel(char * id_cpu) {
    inicializar_cliente_interrupt(id_cpu);
    inicializar_cliente_dispatch(id_cpu);
}

int main(int argc, char * argv[]) {
    inicializar();
    validar_argumentos(argc, argv);
    char * id_cpu = argv[1];
    log_debug(logger, "[CPU-MAIN] Iniciando instancia: %s", id_cpu);
    inicializar_memoria_fisica();
    inicializar_cache();
    inicializar_tlb();
    inicializar_semaforos_kernel();
    inicializar_conexiones_kernel(id_cpu);

    sem_wait_or_error(&sem_ejecucion_finalizada);
}
