#include <utils/config.h>
char * config_obtener_o_abortar_string(char * key) {
    if (!config_has_property(config, key)) {
        log_error_and_abort(logger, "La configuracion [%s] es requerida", key);
    }

    return config_get_string_value(config, key);
}

int config_obtener_o_abortar_int(char * key) {
    if (!config_has_property(config, key)) {
        log_error_and_abort(logger, "La configuracion [%s] es requerida", key);
    }

    return config_get_int_value(config, key);
}

double config_obtener_o_abortar_double(char * key) {
    if (!config_has_property(config, key)) {
        log_error_and_abort(logger, "La configuracion [%s] es requerida", key);
    }

    return config_get_double_value(config, key);
}