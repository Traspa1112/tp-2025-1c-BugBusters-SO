#include <utils/config.h>
char * config_obtener_string_o_abortar(char * key) {
    if (!config_has_property(config, key)) {
        log_error_and_abort(logger, "La configuracion [%s] es requerida", key);
    }

    return config_get_string_value(config, key);
}

int config_obtener_int_o_abortar(char * key) {
    if (!config_has_property(config, key)) {
        log_error_and_abort(logger, "La configuracion [%s] es requerida", key);
    }

    return config_get_int_value(config, key);
}

double config_obtener_double_o_abortar(char * key) {
    if (!config_has_property(config, key)) {
        log_error_and_abort(logger, "La configuracion [%s] es requerida", key);
    }

    return config_get_double_value(config, key);
}