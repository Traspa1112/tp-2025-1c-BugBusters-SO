#ifndef CPU_CONFIGURACION_H_

#define CPU_CONFIGURACION_H_

#include <utils/archivos.h>
#include <utils/init.h>
#include <cache.h>
#include <tlb.h>

typedef struct {
    char * ip_memoria;
    int puerto_memoria;
    char * ip_kernel;
    int puerto_kernel_dispatch;
    int puerto_kernel_interrupt;
    int entradas_tlb;
    algoritmo_reemplazo_tlb_t reemplazo_tlb;
    int entradas_cache;
    algoritmo_reemplazo_cache_t reemplazo_cache;
    int retardo_cache;
    char * log_level;
    char * identificador_cpu;
} t_cpuconfig;

extern t_cpuconfig cpuconfig;

bool verificar_configuracion(char * key);
bool es_puerto_valido(int port);
void inicializar_configuracion();

#endif