#include <utils/config.h>
#include <utils/init.h>

#define NOMBRE_ARCHIVO_CONFIG "config.cfg"

#define KEY_LOG_LEVEL "LOG_LEVEL"
#define KEY_NOMBRE_MODULO "NOMBRE_MODULO"

t_config * config;
char *nivel_log, *nombre_modulo;
int conexion;

t_config * iniciar_config(void) {
    t_config * nuevo_config = config_create(NOMBRE_ARCHIVO_CONFIG);

    if (nuevo_config == NULL) {
        printf("[INIT] Error obteniendo las configuraciones de %s", NOMBRE_ARCHIVO_CONFIG);
        abort();
    }

    return nuevo_config;
}

void inicializar(char * identificador) {
    if(identificador == NULL){
        identificador = "";
    }
    
    config = iniciar_config();
    nivel_log = config_obtener_string_o_abortar(KEY_LOG_LEVEL);
    nombre_modulo = config_obtener_string_o_abortar(KEY_NOMBRE_MODULO);
    char * nombre_logger = malloc(strlen(nombre_modulo) + strlen(identificador) + 1 + 4);

    sprintf(nombre_logger, "%s%s.log", nombre_modulo, identificador);
    logger = log_create(nombre_logger, nombre_modulo, true, log_level_from_string(nivel_log));
    free(nombre_logger);
}

void liberar_conexion(int socket_cliente) {
    close(socket_cliente);
}

// TODO: Revisar si debería quedar acá
void liberar() {
    log_destroy(logger);
    config_destroy(config);
    liberar_conexion(conexion);
}