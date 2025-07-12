#include <stdlib.h>
#include <string.h>
#include <commons/config.h>
#include <cpu.h>
#include <kernel/dispatch.h>
#include <kernel/interrupciones.h>
#include <memoria/memoria.h>
#include <utils/logs.h>
#include <tlb.h>

static bool es_identificador_valido(const char* id_cpu) {
    if(id_cpu == NULL) {
        return false;
    }

    int id_int = (int)strtoul(id_cpu, NULL, 10);
    /* Keeping it in 0 .. 99 range for simplicity */
    return id_int >= 0 && id_int < 100;
}

int main(int argc, char* argv[]) {
     if(argc < 2) {
        return NULL;
    }

    char * id_cpu = argv[1];
    
    if(!es_identificador_valido(id_cpu)) {
        return -1;
    }

    inicializar(id_cpu);

    log_debug(logger, "[CPU] - %s iniciando...", id_cpu);

    log_debug(logger, "[CPU] - Inicializando dispatch...");
    inicializar_cliente_dispatch();
    log_debug(logger, "[CPU] - Dispatch OK");

    log_debug(logger, "[CPU] - Inicializando interrupciones...");
    crear_hilo_interrupciones();
    log_debug(logger, "[CPU] - Interrupciones OK");

    log_debug(logger, "[CPU] - Inicializando memoria...");
    inicializar_memoria();
    log_debug(logger, "[CPU] - Memoria OK");
    
    log_debug(logger, "[CPU] - Inicializando MMU...");
    inicializar_mmu();
    log_debug(logger, "[CPU] - MMU OK");

    log_debug(logger, "[CPU] - Inicializando TLB...");
    inicializar_tlb();
    log_debug(logger, "[CPU] - TLB OK");
    
    log_debug(logger, "[CPU] - Inicializando cache...");
    inicializar_cache();
    log_debug(logger, "[CPU] - Cache OK");

    // TODO: CPU

    log_debug(logger, "[CPU] - %s deteniendose...", id_cpu);

    return 0;
}
