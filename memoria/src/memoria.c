#include <memoria.h>
#define KEY_TAMANIO_MEMORIA "TAM_MEMORIA"
#define KEY_TAMANIO_PAGINA "TAM_PAGINA"

void* memoria_principal;
size_t cantidad_marcos;

void inicializar_memoria(){
    bool tiene_tamanio_memoria = config_has_property(config, KEY_TAMANIO_MEMORIA);
    bool tiene_tamanio_pagina = config_has_property(config, KEY_TAMANIO_PAGINA);

    if(!tiene_tamanio_memoria){
        log_error_and_abort(logger, "La configuracion [%s] es requerida", KEY_TAMANIO_MEMORIA);
        return;
    }

    if(!tiene_tamanio_pagina){
        log_error_and_abort(logger, "La configuracion [%s] es requerida", KEY_TAMANIO_PAGINA);
        return;
    }

    uint32_t tamanio_memoria = config_get_int_value(config, KEY_TAMANIO_MEMORIA);
    uint32_t tamanio_pagina = config_get_int_value(config, KEY_TAMANIO_PAGINA);

    memoria_principal = malloc(tamanio_memoria);

    if(!memoria_principal){
        log_error_and_abort(logger, "No se logro reservar la memoria principal");
        return;
    }

    cantidad_marcos = tamanio_memoria / tamanio_pagina;
}