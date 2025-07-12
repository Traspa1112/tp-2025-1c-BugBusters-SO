#include <stdlib.h>
#include <string.h>
#include <commons/config.h>
#include "cpu.h"
#include <kernel/dispatch.h>
#include <kernel/interrupciones.h>
#include <memoria/memoria.h>
#include <utils/logs.h>
#include <memoria/tlb.h>

#define NOMBRE_LOG "./config.cfg"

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


static pthread_t hilo_cpu;

static char* crear_ruta_archivo_log(const char* const ruta, const char* id_cpu) {
    char* ruta_completa;
    int tamanio_ruta;

    if(ruta == NULL) {
        return NULL;
    }

    tamanio_ruta = strlen(ruta) + 12; // 10 for the filename + 1 for the separator + 1 for the string terminator

    ruta_completa = (char *)malloc(tamanio_ruta * sizeof(char));
    if(ruta_completa == NULL) {
        return NULL;
    }

    snprintf(ruta_completa, tamanio_ruta, "%s\\cpu_%s.log", ruta, id_cpu);
    
    return ruta_completa;
}

static void destruir_ruta_archivo_log(const char* ruta) {
    if(ruta == NULL) {
        return;
    }

    free((void *) ruta);
}

static t_log* crear_logger(const char* id_cpu, const t_config* config) {
    t_log* logger;
    if(!config_has_property((t_config *) config, KEY_LOG_DIRECTORIO_SALIDA)) {
        return NULL;
    }

    if(!config_has_property((t_config *) config, KEY_LOG_LEVEL)) {
        return NULL;
    }

    const char* directorio_salida = config_get_string_value((t_config *) config, KEY_LOG_DIRECTORIO_SALIDA);
    const char* nombre_log = crear_ruta_archivo_log(directorio_salida, id_cpu);
    if(nombre_log == NULL) {
        return NULL;
    }

    t_log_level log_level = log_level_from_string(config_get_string_value((t_config *) config, KEY_LOG_LEVEL));
    logger = log_create((char *) nombre_log, "cpu", true, log_level);
    destruir_ruta_archivo_log(nombre_log);

    return logger;
}

/**
 * Obtiene el id de cpu a partir de los argumentos.
 * 
*/
static char* obtener_id(int cantidad_args, char* lista_argumentos[]) {
    if(cantidad_args < 2) {
        return NULL;
    }

    return lista_argumentos[1];
}

static bool es_identificador_valido(const char* id_cpu) {
    if(id_cpu == NULL) {
        return false;
    }

    int id_int = (int)strtoul(id_cpu, NULL, 10);
    /* Keeping it in 0 .. 99 range for simplicity */
    return id_int >= 0 && id_int < 100;
}

static bool es_configuracion_memoria_valida(const t_config* config) {
    if(config == NULL) {
        return false;
    }

    bool tiene_ip = config_has_property((t_config *) config, KEY_IP_MEMORIA);
    bool tiene_puerto = config_has_property((t_config *) config, KEY_PUERTO_MEMORIA);

    return tiene_ip && tiene_puerto;
}

static bool es_puerto_valido(int port) {
    return port > 0 && port < 65535;
}

static bool es_configuracion_kernel_valida(const t_config* config) {
    if(config == NULL) {
        return false;
    }

    bool tiene_ip = config_has_property((t_config *) config, KEY_IP_KERNEL);
    if(!tiene_ip) {
        return false;
    }

    bool tiene_puerto_dispatch = config_has_property((t_config *) config, KEY_PUERTO_KERNEL_DISPATCH);
    bool tiene_puerto_interrupciones = config_has_property((t_config *) config, KEY_PUERTO_KERNEL_INTERRUPT);
    if(!tiene_puerto_dispatch || !tiene_puerto_interrupciones) {
        return false;
    }

    int puerto_dispatch = config_get_int_value((t_config *) config, KEY_PUERTO_KERNEL_DISPATCH);
    int puerto_interrupt = config_get_int_value((t_config *) config, KEY_PUERTO_KERNEL_INTERRUPT);

    if(!es_puerto_valido(puerto_dispatch)) {
        return false;
    }

    if (!es_puerto_valido(puerto_interrupt)) {
        return false;
    }

    if(puerto_dispatch == puerto_interrupt) {
        return false;
    }

    return true;
}

static bool es_configuracion_valida(const t_config* config) {
    if(config == NULL) {
        return false;
    }

    if(!es_configuracion_memoria_valida((t_config *) config)) {
        return false;
    }

    if(!es_configuracion_kernel_valida((t_config *) config)) {
        return false;
    }

    return true;
}

int main(int argc, char* argv[]) {
    char* id_cpu;
    t_config* configuracion;
    
    id_cpu = obtener_id(argc, argv);
    if(!es_identificador_valido(id_cpu)) {
        return -1;
    }

    configuracion = config_create(NOMBRE_LOG);
    if(configuracion == NULL) {
        return -1;
    }

    // Validar configuracion
    if(!es_configuracion_valida(configuracion)) {
        return -1;
    }
    
    logger = crear_logger(id_cpu, configuracion);
    if(logger == NULL) {
        config_destroy(configuracion);

        return -1;
    }

    log_debug(logger, "CPU %s INICIANDO...", id_cpu);

    /** Inicializacion de kernel */
    log_debug(logger, "Inicializando dispatch...");
    char* ip = config_get_string_value((t_config *) configuracion, KEY_IP_KERNEL);
    char* puerto = config_get_string_value((t_config *) configuracion, KEY_PUERTO_KERNEL_DISPATCH);
    
    inicializar_cliente_dispatch(id_cpu, ip, puerto);
    log_debug(logger, "Dispatch OK");

    log_debug(logger, "Inicializando interrupciones...");
    puerto = config_get_string_value((t_config *) configuracion, KEY_PUERTO_KERNEL_INTERRUPT);
    crear_hilo_interrupciones(ip, puerto);
    log_debug(logger, "Interrupciones OK");

    log_debug(logger, "Inicializando memoria...");
    ip = config_get_string_value((t_config *) configuracion, KEY_IP_MEMORIA);
    puerto = config_get_string_value((t_config *) configuracion, KEY_PUERTO_MEMORIA);

    uint32_t tamanio_pagina;
    uint32_t cantidad_niveles;
    uint32_t entradas_nivel;
    inicializar_memoria(ip, puerto, &cantidad_niveles, &tamanio_pagina, &entradas_nivel);
    inicializar_mmu(cantidad_niveles, tamanio_pagina, entradas_nivel);
    log_debug(logger, "Memoria OK");

    int cantidad_de_entradas_tlb = config_get_int_value((t_config *) configuracion, KEY_ENTRADAS_TLB);
    char * algoritmo_reemplazo = config_get_string_value((t_config *) configuracion, KEY_REEMPLAZO_TLB);

    algoritmo_reemplazo_tlb_t algoritmo_reemplazo_tlb;

    if(strcmp(algoritmo_reemplazo, "LRU") == 0){
        algoritmo_reemplazo_tlb = TLB_LRU;
    }else if(strcmp(algoritmo_reemplazo, "FIFO") == 0){
        algoritmo_reemplazo_tlb = TLB_FIFO;
    }

    inicializar_tlb((uint32_t)cantidad_de_entradas_tlb, algoritmo_reemplazo_tlb);

    int cantidad_de_entradas_cache = config_get_int_value((t_config *) configuracion, KEY_ENTRADAS_CACHE);
    algoritmo_reemplazo = config_get_string_value((t_config *) configuracion, KEY_REEMPLAZO_CACHE);
    int retardo_cache = config_get_int_value((t_config *) configuracion, KEY_RETARDO_CACHE);


    algoritmo_reemplazo_cache_t algoritmo_reemplazo_cache;

    if(strcmp(algoritmo_reemplazo, "CLOCK") == 0){
        algoritmo_reemplazo_cache = CACHE_CLOCK;
    }else if(strcmp(algoritmo_reemplazo, "CLOCK-M") == 0){
        algoritmo_reemplazo_cache = CACHE_CLOCK_M;
    }

    inicializar_cache((uint32_t)cantidad_de_entradas_cache, algoritmo_reemplazo_cache, (uint32_t)retardo_cache);

    hilo_cpu = crear_hilo_cpu();

    // Espera a que finalice la CPU
    pthread_join(hilo_cpu, NULL);

    /* Lógica de limpieza */

    log_debug(logger, "CPU %s DETENIENDOSE...", id_cpu);

    config_destroy(configuracion);
    log_destroy(logger);

    return 0;
}
