#include <memoria.h>
#define KEY_PUERTO_ESCUCHA "PUERTO_ESCUCHA"
#define KEY_TAMANIO_MEMORIA "TAM_MEMORIA"
#define KEY_TAMANIO_PAGINA "TAM_PAGINA"
#define KEY_ENTRADAS_POR_TABLA "ENTRADAS_POR_TABLA"
#define KEY_CANTIDAD_NIVELES "CANTIDAD_NIVELES"
#define KEY_RETARDO_MEMORIA "RETARDO_MEMORIA"
#define KEY_PATH_SWAPFILE "PATH_SWAPFILE"
#define KEY_RETARDO_SWAP "RETARDO_SWAP"
#define KEY_LOG_LEVEL "LOG_LEVEL"
#define KEY_PATH_INSTRUCCIONES "PATH_INSTRUCCIONES"
#define KEY_DUMP_PATH "DUMP_PATH"

void* memoria_principal;
t_memconfig memconfig;

bool verificar_configuracion(char* key){
    bool tiene_configuracion = config_has_property(config, key);

    if(!tiene_configuracion){
        log_error_and_abort(logger, "La configuracion [%s] es requerida", key);
    }

    return tiene_configuracion;
}

bool es_puerto_valido(int port){
    return port >= 1024 && port <= 65535;
}

void inicializar_configuracion(){
    if(config == NULL){
        log_error_and_abort(logger, "La configuracion de la memoria es requerida");
        return;
    }

    verificar_configuracion(KEY_PUERTO_ESCUCHA);
    verificar_configuracion(KEY_TAMANIO_MEMORIA);
    verificar_configuracion(KEY_TAMANIO_PAGINA);
    verificar_configuracion(KEY_ENTRADAS_POR_TABLA);
    verificar_configuracion(KEY_CANTIDAD_NIVELES);
    verificar_configuracion(KEY_RETARDO_MEMORIA);
    verificar_configuracion(KEY_PATH_SWAPFILE);
    verificar_configuracion(KEY_RETARDO_SWAP);
    verificar_configuracion(KEY_LOG_LEVEL);
    verificar_configuracion(KEY_DUMP_PATH);
    verificar_configuracion(KEY_PATH_INSTRUCCIONES);

    memconfig.puerto_memoria = config_get_int_value(config, KEY_PUERTO_ESCUCHA);
    memconfig.tamanio_memoria = config_get_int_value(config, KEY_TAMANIO_MEMORIA);
    memconfig.tamanio_pagina = config_get_int_value(config, KEY_TAMANIO_PAGINA);
    memconfig.entradas_por_tabla = config_get_int_value(config, KEY_ENTRADAS_POR_TABLA);
    memconfig.cantidad_niveles = config_get_int_value(config, KEY_CANTIDAD_NIVELES);
    memconfig.retardo_memoria = config_get_int_value(config, KEY_RETARDO_MEMORIA);
    memconfig.direccion_archivo_swap = config_get_string_value(config, KEY_PATH_SWAPFILE);
    memconfig.retardo_swap = config_get_int_value(config, KEY_RETARDO_SWAP);
    memconfig.log_level = config_get_string_value(config, KEY_LOG_LEVEL);
    memconfig.direccion_carpeta_dump = config_get_string_value(config, KEY_DUMP_PATH);
    memconfig.direccion_carpeta_instrucciones = config_get_string_value(config, KEY_PATH_INSTRUCCIONES);

    es_puerto_valido(memconfig.puerto_memoria);

    crear_archivo_si_no_existe(memconfig.direccion_archivo_swap);
    crear_directorio_si_no_existe(memconfig.direccion_carpeta_dump);
    crear_directorio_si_no_existe(memconfig.direccion_carpeta_instrucciones);
}

void inicializar_memoria(){
    memoria_principal = malloc(memconfig.tamanio_memoria);

    if(!memoria_principal){
        log_error_and_abort(logger, "No se logro reservar la memoria principal");
        return;
    }
}