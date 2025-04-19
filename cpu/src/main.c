#include <stdlib.h>
#include <string.h>
#include <commons/log.h>
#include <commons/config.h>
#include "cpu.h"

#define NOMBRE_LOG "./config.cfg"

#define KEY_LOG_LEVEL "LOG_LEVEL"
#define KEY_LOG_DIRECTORIO_SALIDA "LOG_DIRECTORIO_SALIDA"

static char* crear_ruta_archivo_log(const char* const ruta, int id_cpu) {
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

    snprintf(ruta_completa, tamanio_ruta, "%s\\cpu_%02d.log", ruta, id_cpu);
    
    return ruta_completa;
}

static void destruir_ruta_archivo_log(const char* ruta) {
    if(ruta == NULL) {
        return;
    }

    free((void *) ruta);
}

static t_log* crear_logger(int id_cpu, const t_config* config) {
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
static int obtener_id(int cantidad_args, char* lista_argumentos[]) {
    if(cantidad_args < 2) {
        return -1;
    }

    return (int) strtol(lista_argumentos[1], (char **)NULL, 10);    
}

int main(int argc, char* argv[]) {
    int id_cpu;
    t_log* logger;
    t_config* configuracion;
    
    id_cpu = obtener_id(argc, argv);
    if(!es_identificador_valido(id_cpu)) {
        return -1;
    }

    configuracion = config_create(NOMBRE_LOG);
    if(configuracion == NULL) {
        return -1;
    }
    
    logger = crear_logger(id_cpu, configuracion);

    if(logger == NULL) {
        config_destroy(configuracion);

        return -1;
    }

    log_debug(logger, "CPU %02d INICIANDO...", id_cpu);

    int return_code = correr_cpu(id_cpu, configuracion, logger);

    log_debug(logger, "CPU %02d DETENIENDOSE...", id_cpu);

    config_destroy(configuracion);
    log_destroy(logger);

    return return_code;
}
