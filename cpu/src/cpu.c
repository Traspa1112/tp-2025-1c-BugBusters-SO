#include "cpu.h"

bool es_identificador_valido(int id_cpu) {
    /* Keeping it in 0 .. 99 range for simplicity */
    return id_cpu >= 0 && id_cpu < 100;
}

static bool es_configuracion_memoria_valida(const t_config* config) {
    if(config == NULL) {
        return false;
    }

    bool tiene_ip = config_has_property(config, "IP_MEMORIA");
    bool tiene_puerto = config_has_property(config, "PUERTO_MEMORIA");

    return tiene_ip && tiene_puerto;
}

static bool es_puerto_valido(int port) {
    return port > 0 && port < 65535;
}

static bool es_configuracion_kernel_valida(const t_config* config) {
    if(config == NULL) {
        return false;
    }

    bool tiene_ip = config_has_property(config, "IP_KERNEL");
    bool tiene_puerto_dispatch = config_has_property(config, "PUERTO_KERNEL_DISPATCH");
    bool tiene_puerto_interrupciones = config_has_property(config, "PUERTO_KERNEL_INTERRUPT");

    int puerto_dispatch = config_get_int_value(config, "PUERTO_KERNEL_DISPATCH");
    int puerto_interrupt = config_get_int_value(config, "PUERTO_KERNEL_INTERRUPT");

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

    if(!es_configuracion_memoria_valida(config)) {
        return false;
    }

    if(!es_configuracion_kernel_valida(config)) {
        return false;
    }

    return true;
}

int correr_cpu(int id, const t_config* config, const t_log* logger) 
{
    // Validar parametros
    if(!es_identificador_valido(id)) {
        return -1;
    }

    // Validar configuracion
    if(!es_configuracion_valida(config)) {
        return -1;
    }

    // crear sockets

    // Escuchar sockets

    

    return 0;
}