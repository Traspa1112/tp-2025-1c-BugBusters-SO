#include <cache.h>

cache_t * cache = NULL;

void inicializar_cache() {
    cache = malloc(sizeof(cache_t));
    if (cache == NULL) {
        log_error_and_abort(logger, "[CACHE] No hay memoria suficiente para inicializar la caché");
    }

    char * algoritmo_reemplazo = config_obtener_string_o_abortar("REEMPLAZO_CACHE");
    if (strcmp(algoritmo_reemplazo, "CLOCK") == 0) {
        cache->algoritmo_reemplazo = CACHE_CLOCK;
    } else if (strcmp(algoritmo_reemplazo, "CLOCK-M") == 0) {
        cache->algoritmo_reemplazo = CACHE_CLOCK_M;
    } else {
        log_error_and_abort(logger, "[CACHE] Algoritmo de reemplazo de caché inválido. Se esperaba [CLOCK|CLOCK-M], se recibió: %s", algoritmo_reemplazo);
    }

    cache->puntero_clock = 0;
    cache->cantidad_entradas = config_obtener_int_o_abortar("ENTRADAS_CACHE");
    cache->habilitada = cache->cantidad_entradas > 0;
    cache->retardo = (uint32_t)config_obtener_int_o_abortar("RETARDO_CACHE");

    cache->entradas = calloc(cache->cantidad_entradas, sizeof(entrada_cache_t));

    if (cache->entradas == NULL) {
        log_error_and_abort(logger, "[CACHE] No hay memoria suficiente para inicializar las entradas de la caché");
    }
}

void finalizar_cache() {
    for (int i = 0; i < cache->cantidad_entradas; i++) {
        if (cache->entradas[i].contenido != NULL) {
            free(cache->entradas[i].contenido);
        }
    }
    free(cache->entradas);
    free(cache);
}

entrada_cache_t * cache_buscar_espacio_libre() {
    for (int i = 0; i < cache->cantidad_entradas; i++) {
        if (!cache->entradas[i].bit_presencia) {
            return &(cache->entradas[i]);
        }
    }

    return NULL;
}

entrada_cache_t * cache_buscar_victima() {
    switch (cache->algoritmo_reemplazo) {
    case CACHE_CLOCK:
        return cache_buscar_victima_clock();
    case CACHE_CLOCK_M:
        return cache_buscar_victima_clock_modificado();
    default:
        log_error_and_abort(logger, "[CACHE] - El algoritmo de reemplazo indicado es invalido.");
        return NULL;
    }
}

entrada_cache_t * cache_buscar_victima_clock() {
    int vueltas = 0;

    while (vueltas < (2 * cache->cantidad_entradas)) {
        entrada_cache_t * entrada = &cache->entradas[cache->puntero_clock];
        cache->puntero_clock = (cache->puntero_clock + 1) % cache->cantidad_entradas;

        if (!entrada->bit_uso) {
            return entrada;
        } else {
            entrada->bit_uso = false;
            vueltas++;
        }
    }

    log_error_and_abort(logger, "[CACHE] - El algoritmo de CLOCK no encontro una victima disponible.");
    return NULL;
}

entrada_cache_t * cache_buscar_victima_clock_modificado() {
    int vueltas = 0;

    // Ejecuta 2 veces las 2 pasadas, no se queda ejecutando infinitamente.
    while (vueltas < 2) {
        // Primera pasada: buscando (0, 0)
        for (int i = 0; i < cache->cantidad_entradas; i++) {
            entrada_cache_t * entrada = &cache->entradas[cache->puntero_clock];
            cache->puntero_clock = (cache->puntero_clock + 1) % cache->cantidad_entradas;

            if (!entrada->bit_uso && !entrada->bit_modificado) {
                return entrada;
            }
        }

        // Segunda pasada: buscando (0, 1)
        for (int i = 0; i < cache->cantidad_entradas; i++) {
            entrada_cache_t * entrada = &cache->entradas[cache->puntero_clock];
            cache->puntero_clock = (cache->puntero_clock + 1) % cache->cantidad_entradas;

            if (!entrada->bit_uso && entrada->bit_modificado) {
                return entrada;
            } else {
                // Se reinicia el bit de uso como parte del algoritmo
                entrada->bit_uso = false;
            }
        }
        vueltas++;
    }

    log_error_and_abort(logger, "[CACHE] - El algoritmo de CLOCK-M no encontro una victima disponible.");
    return NULL;
}

entrada_cache_t * cache_buscar_entrada(uint32_t pid, uint32_t pagina) {
    for (int i = 0; i < cache->cantidad_entradas; i++) {
        entrada_cache_t * entrada = &cache->entradas[i];
        if (entrada->bit_presencia && entrada->pid == pid && entrada->pagina == pagina) {
            return entrada;
        }
    }

    return NULL;
}

bool bajar_a_memoria(uint32_t pid, uint32_t pagina, void * contenido) {
    uint32_t nro_marco;

    bool operacion_exitosa = obtener_nro_marco(pid, pagina, &nro_marco);
    if (!operacion_exitosa) {
        log_error(logger, "[CACHE] - Error al obtener el número de marco para escribir en memoria física al reemplazar una entrada de la caché. PID: %u - Pagina: %u", pid, pagina);
        return false;
    }

    log_info(logger, "PID: %u - Memory Update - Pagina: %u - Frame: %u", pid, pagina, nro_marco);

    return memoria_fisica_escribir_marco(pid, nro_marco, contenido);
}

entrada_cache_t * cache_guardar_marco(uint32_t pid, uint32_t pagina, void * marco) {
    if (!cache->habilitada)
        return NULL;

    espero_retardo_cache();

    entrada_cache_t * victima = cache_buscar_espacio_libre();

    if (victima == NULL) {
        victima = cache_buscar_victima();

        if (victima->bit_modificado) {

            if (!bajar_a_memoria(victima->pid, victima->pagina, victima->contenido)) {
                log_error(logger, "[CACHE] - Error al escribir en memoria física al reemplazar una entrada de la caché. PID: %u - Pagina: %u", victima->pid, victima->pagina);
                // No se libera el frame ya que al no haber podido bajar el contenido a memoria, se perderia si se libera
                return NULL;
            }
        }
    }

    free(victima->contenido);

    victima->pid = pid;
    victima->pagina = pagina;
    victima->contenido = marco;
    victima->bit_uso = true;
    victima->bit_modificado = false;
    victima->bit_presencia = true;

    log_info(logger, "PID: %u - Cache Add - Pagina: %u", pid, pagina);
    return victima;
}

entrada_cache_t * cache_obtener_entrada(uint32_t pid, uint32_t nro_pagina) {
    if (!cache->habilitada)
        return NULL;
    espero_retardo_cache();

    entrada_cache_t * entrada = cache_buscar_entrada(pid, nro_pagina);
    if (entrada != NULL) {
        entrada->bit_uso = true;
        log_info(logger, "PID: %u - Cache Hit - Pagina: %u", pid, nro_pagina);
        return entrada;
    }

    log_info(logger, "PID: %u - Cache Miss - Pagina: %u", pid, nro_pagina);

    uint32_t nro_marco;
    bool operacion_exitosa = obtener_nro_marco(pid, nro_pagina, &nro_marco);
    if (!operacion_exitosa) {
        return NULL;
    }
    char * datos_leidos = malloc(tamanio_pagina);
    if (datos_leidos == NULL) {
        log_error_and_abort(logger, "[CACHE] No hay memoria suficiente para crear las estructuras necesarias para guardar los datos leidos de memoria. PID: %u", pid);
    }
    operacion_exitosa = memoria_fisica_leer_marco(pid, nro_marco, datos_leidos);
    if (!operacion_exitosa) {
        return NULL;
    }

    entrada = cache_guardar_marco(pid, nro_pagina, datos_leidos);
    // No se verifica que sea NULL ya que cuando se llama a esta funcion ya se debe verificar que el resultado no sea NULL

    return entrada;
}

bool escribir_en_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina, uint32_t desplazamiento, char * fuente_datos, uint32_t cantidad_datos) {
    if (!cache->habilitada) {
        uint32_t nro_marco;
        bool operacion_exitosa = obtener_nro_marco(pid, nro_pagina, &nro_marco);
        if (!operacion_exitosa) {
            return false;
        }
        char * datos_a_escribir = malloc(cantidad_datos);
        if (datos_a_escribir == NULL) {
            log_error_and_abort(logger, "[CACHE] No hay memoria suficiente para crear las estructuras necesarias para los datos a escribir en memoria real. PID %u", pid);
        }
        memcpy(datos_a_escribir, fuente_datos, cantidad_datos);
        operacion_exitosa = memoria_fisica_escribir(pid, nro_marco, desplazamiento, datos_a_escribir, cantidad_datos);
        free(datos_a_escribir);
        return operacion_exitosa;
    } else {
        entrada_cache_t * entrada = cache_obtener_entrada(pid, nro_pagina);
        if (entrada == NULL) {
            log_error(logger, "[CACHE] Error obteniendo la entrada requerida para escribir. PID %u. Pagina: %u", pid, nro_pagina);
            return false;
        }
        char * marco = entrada->contenido;
        // Sabemos que existe strncpy pero nos pareció más expresivo esto
        for (int i = 0; i < cantidad_datos; i++) {
            marco[desplazamiento + i] = fuente_datos[i];
        }
        entrada->bit_modificado = true;
        log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: CACHE - Valor: %.*s", pid, cantidad_datos, fuente_datos);

        log_trace(logger, "[CACHE] Se ha escrito en la cache. PID: %u, Pagina: %u, Desplazamiento: %u, Datos: %.*s", pid, nro_pagina, desplazamiento, cantidad_datos, fuente_datos);
        return true;
    }
}

// TODO Chequear si se necesita esta funcion, no se usa y no  tiene sentido llamarla despues de una escritura porque ya deberias tener la entrada_cache_t *
bool informar_escritura(uint32_t pid, uint32_t nro_pagina) {
    if (!cache->habilitada) {
        return true;
    }

    entrada_cache_t * entrada = cache_buscar_entrada(pid, nro_pagina);
    if (entrada == NULL) {
        return false;
    }
    entrada->bit_modificado = true;
    return true;
}

bool escribir_pagina_completa_en_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina, char * fuente_datos) {
    if (string_length(fuente_datos) < tamanio_pagina) {
        log_warning(logger, "[CACHE] Se ha intentado escribir una página completa con menos datos que el tamaño de página. PID: %u", pid);
        return false;
    }
    if (!cache->habilitada) {
        uint32_t nro_marco;
        bool operacion_exitosa = obtener_nro_marco(pid, nro_pagina, &nro_marco);
        if (!operacion_exitosa) {
            return false;
        }
        char * datos_a_escribir = malloc(tamanio_pagina);
        if (datos_a_escribir == NULL) {
            log_error_and_abort(logger, "[CACHE] No hay memoria suficiente para crear las estructuras necesarias para escribir una pagina completa en memoria real. PID %u", pid);
        }
        memcpy(datos_a_escribir, fuente_datos, tamanio_pagina);
        operacion_exitosa = memoria_fisica_escribir_marco(pid, nro_marco, datos_a_escribir);
        free(datos_a_escribir);
        return operacion_exitosa;
    } else {
        entrada_cache_t * entrada = cache_obtener_entrada(pid, nro_pagina);
        if (entrada == NULL) {
            log_error(logger, "[CACHE] Error obteniendo la entrada requerida para escribir pagina completa. PID %u. Pagina: %u", pid, nro_pagina);
            return false;
        }
        char * marco = entrada->contenido;
        // Sabemos que existe strncpy pero nos pareció más expresivo esto
        for (int i = 0; i < tamanio_pagina; i++) {
            marco[i] = fuente_datos[i];
        }
        entrada->bit_modificado = true;
        log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: CACHE - Valor: %.*s", pid, tamanio_pagina, fuente_datos);
        log_trace(logger, "[CACHE] Se ha escrito en la cache una pagina completa. PID: %u, Pagina: %u, Datos: %.*s", pid, nro_pagina, tamanio_pagina, fuente_datos);
        return true;
    }
}

/*

    @return puntero al stream de datos. Debe ser liberado con free!!!
*/
char * leer_de_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina, uint32_t desplazamiento, uint32_t cantidad_datos) {
    if ((desplazamiento + cantidad_datos) > tamanio_pagina) {
        log_warning(logger, "[CACHE] Se están intentando leer más bytes de los que entran en una página. PID: %u", pid);
        return NULL;
    }
    if (!cache->habilitada) {
        uint32_t nro_marco;
        bool operacion_exitosa = obtener_nro_marco(pid, nro_pagina, &nro_marco);
        if (!operacion_exitosa) {
            return NULL;
        }
        char * datos_leidos = malloc(cantidad_datos);
        if (datos_leidos == NULL) {
            log_error_and_abort(logger, "[CACHE] No hay memoria suficiente para crear las estructuras necesarias para leer de memoria real. PID %u", pid);
        }
        operacion_exitosa = memoria_fisica_leer(pid, nro_marco, desplazamiento, cantidad_datos, datos_leidos);
        if (!operacion_exitosa) {
            return NULL;
        }
        return datos_leidos;
    } else {
        entrada_cache_t * entrada = cache_obtener_entrada(pid, nro_pagina);
        if (entrada == NULL) {
            log_error(logger, "[CACHE] Error obteniendo la entrada requerida para leer. PID %u. Pagina: %u", pid, nro_pagina);
            return NULL;
        }
        char * marco = entrada->contenido;
        char * datos_leidos = malloc(cantidad_datos);
        if (datos_leidos == NULL) {
            log_error_and_abort(logger, "[CACHE] No hay memoria suficiente para crear las estructuras necesarias para leer. PID %u", pid);
        }
        log_info(logger, "PID: %u - Acción: LEER - Dirección Física: CACHE - Valor: %.*s", pid, cantidad_datos, marco+desplazamiento);

        return memcpy(datos_leidos, marco + desplazamiento, cantidad_datos);
    }
}

char * leer_pagina_completa_de_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina) {
    if (!cache->habilitada) {
        uint32_t nro_marco;
        bool operacion_exitosa = obtener_nro_marco(pid, nro_pagina, &nro_marco);
        if (!operacion_exitosa) {
            return false;
        }
        char * datos_leidos = malloc(tamanio_pagina);
        if (datos_leidos == NULL) {
            log_error_and_abort(logger, "[CACHE] No hay memoria suficiente para crear las estructuras necesarias para leer una pagina completa de memoria real. PID %u", pid);
        }
        operacion_exitosa = memoria_fisica_leer_marco(pid, nro_marco, datos_leidos);
        if (!operacion_exitosa) {
            return NULL;
        }
        return datos_leidos;
    } else {
        entrada_cache_t * entrada = cache_obtener_entrada(pid, nro_pagina);
        if (entrada == NULL) {
            log_error(logger, "[CACHE] Error obteniendo la entrada requerida para leer una pagina competa. PID %u. Pagina: %u", pid, nro_pagina);
            return NULL;
        }
        char * marco = entrada->contenido;
        char * datos_leidos = malloc(tamanio_pagina);
        if (datos_leidos == NULL) {
            log_error_and_abort(logger, "[CACHE] No hay memoria suficiente para crear las estructuras necesarias para leer una pagina completa. PID %u", pid);
        }
        log_info(logger, "PID: %u - Acción: LEER - Dirección Física: CACHE - Valor: %.*s", pid, tamanio_pagina, marco);
        return memcpy(datos_leidos, marco, tamanio_pagina);
    }
}

void espero_retardo_cache() {
    usleep(cache->retardo * 1000);
}

void eliminar_entradas_cache() {
    for (int i = 0; i < cache->cantidad_entradas; i++) {
        entrada_cache_t * entrada = &cache->entradas[i];
        if (entrada->bit_presencia && entrada->bit_modificado) {
            if (!bajar_a_memoria(entrada->pid, entrada->pagina, entrada->contenido)) {
                // Se aborta ya que al no poder bajar a memoria el contenido, se perderia el contenido si se elimina la cache pero no se puede seguir ejecutando el cpu ya que la cache seria sobreescrita
                log_error_and_abort(logger, "[CPU] - Error al escribir en memoria física al reemplazar una entrada de la caché. PID: %u - Pagina: %u", entrada->pid, entrada->pagina);
            }
        }
        entrada->bit_presencia = false;
    }
}