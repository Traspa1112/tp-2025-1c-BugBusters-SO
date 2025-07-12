#include <configuracion.h>

#define KEY_LOG_LEVEL "LOG_LEVEL"
#define KEY_LOG_DIRECTORIO_SALIDA "LOG_DIRECTORIO_SALIDA"

#define KEY_IP_MEMORIA "IP_MEMORIA"
#define KEY_PUERTO_MEMORIA "PUERTO_MEMORIA"
#define KEY_IP_KERNEL "IP_KERNEL"
#define KEY_PUERTO_KERNEL_DISPATCH "PUERTO_KERNEL_DISPATCH"
#define KEY_PUERTO_KERNEL_INTERRUPT "PUERTO_KERNEL_INTERRUPT"

#define KEY_ENTRADAS_TLB "ENTRADAS_TLB"
#define KEY_REEMPLAZO_TLB "REEMPLAZO_TLB"

#define KEY_ENTRADAS_CACHE "ENTRADAS_CACHE"
#define KEY_REEMPLAZO_CACHE "REEMPLAZO_CACHE"
#define KEY_RETARDO_CACHE "RETARDO_CACHE"

bool verificar_configuracion(char * key) {
    bool tiene_configuracion = config_has_property(config, key);

    if (!tiene_configuracion) {
        log_error_and_abort(logger, "[MEMORIA] - La configuracion [%s] es requerida", key);
    }

    return tiene_configuracion;
}

bool es_puerto_valido(int port) {
    return port >= 1024 && port <= 65535;
}

void inicializar_configuracion(char * identificador_cpu) {
    if (config == NULL) {
        log_error_and_abort(logger, "[MEMORIA] - La configuracion de la memoria es requerida");
        return;
    }

    verificar_configuracion(KEY_IP_MEMORIA);
    verificar_configuracion(KEY_PUERTO_MEMORIA);
    verificar_configuracion(KEY_IP_KERNEL);
    verificar_configuracion(KEY_PUERTO_KERNEL_DISPATCH);
    verificar_configuracion(KEY_PUERTO_KERNEL_INTERRUPT);
    verificar_configuracion(KEY_ENTRADAS_TLB);
    verificar_configuracion(KEY_REEMPLAZO_TLB);
    verificar_configuracion(KEY_ENTRADAS_CACHE);
    verificar_configuracion(KEY_REEMPLAZO_CACHE);
    verificar_configuracion(KEY_RETARDO_CACHE);

    cpuconfig.ip_memoria = config_get_int_value(config, KEY_IP_MEMORIA);
    cpuconfig.puerto_memoria = config_get_int_value(config, KEY_PUERTO_MEMORIA);
    cpuconfig.ip_kernel = config_get_int_value(config, KEY_IP_KERNEL);
    cpuconfig.puerto_kernel_dispatch = config_get_int_value(config, KEY_PUERTO_KERNEL_DISPATCH);
    cpuconfig.puerto_kernel_interrupt = config_get_int_value(config, KEY_PUERTO_KERNEL_INTERRUPT);
    cpuconfig.entradas_tlb = config_get_int_value(config, KEY_ENTRADAS_TLB);
    char * reemplazo_tlb = config_get_string_value(config, KEY_REEMPLAZO_TLB);
    
    if(strcmp(reemplazo_tlb, "LRU") == 0){
        cpuconfig.reemplazo_tlb = TLB_LRU;
    }else if(strcmp(reemplazo_tlb, "FIFO") == 0){
        cpuconfig.reemplazo_tlb = TLB_FIFO;
    }
    
    cpuconfig.entradas_cache = config_get_int_value(config, KEY_ENTRADAS_CACHE);
    char * reemplazo_cache = config_get_string_value(config, KEY_REEMPLAZO_CACHE);
    
    algoritmo_reemplazo_cache_t algoritmo_reemplazo_cache;

    if(strcmp(reemplazo_cache, "CLOCK") == 0){
        cpuconfig.reemplazo_cache = CACHE_CLOCK;
    }else if(strcmp(reemplazo_cache, "CLOCK-M") == 0){
        cpuconfig.reemplazo_cache = CACHE_CLOCK_M;
    }

    cpuconfig.retardo_cache = config_get_string_value(config, KEY_RETARDO_CACHE);
    cpuconfig.log_level = config_get_string_value(config, KEY_RETARDO_CACHE);

    cpuconfig.identificador_cpu = identificador_cpu;

    es_puerto_valido(cpuconfig.puerto_memoria);
    es_puerto_valido(cpuconfig.puerto_kernel_dispatch);
    es_puerto_valido(cpuconfig.puerto_kernel_interrupt);
}