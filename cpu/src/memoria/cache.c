#include <memoria/cache.h>

cache_t * cache = NULL;

void inicializar_cache(uint32_t cantidad_entradas, algoritmo_reemplazo_cache_t algoritmo_reemplazo, uint32_t retardo){
    cache = (cache_t *)calloc(cantidad_entradas, sizeof(cache_t));
    cache->puntero_clock = 0;
    cache->cantidad_entradas = cantidad_entradas;
    cache->habilitada = cantidad_entradas > 0;
    cache->algoritmo_reemplazo = algoritmo_reemplazo;
    cache->retardo = retardo;

    cache->entradas = calloc(cantidad_entradas, sizeof(entrada_cache_t));

    if(cache == NULL) {
        log_error_and_abort(logger, "Error al obtener memoria para la cache");
    }
}

int cache_buscar_espacio_libre() {
    for (int i = 0; i < cache->cantidad_entradas; i++) {
        if (!cache->entradas[i].bit_presencia) {
            return i;
        }
    }

    return -1;
}

int cache_buscar_victima(){
    switch(cache->algoritmo_reemplazo){
        case CACHE_CLOCK:
            return cache_buscar_victima_clock();
        case CACHE_CLOCK_M:
            return cache_buscar_victima_clock_modificado();
        default:
            log_error_and_abort(logger, "[CPU] - El algoritmo de reemplazo indicado es invalido.");
            return -1;
    }
}

int cache_buscar_victima_clock() {
    int vueltas = 0;

    while (vueltas < 2 * cache->cantidad_entradas) {
        entrada_cache_t* entrada = &cache->entradas[cache->puntero_clock];

        if (!entrada->bit_presencia) {
            return cache->puntero_clock;
        }

        if (!entrada->bit_uso) {
            return cache->puntero_clock;
        }

        entrada->bit_uso = false;

        cache->puntero_clock = (cache->puntero_clock + 1) % cache->cantidad_entradas;
        vueltas++;
    }

    log_error_and_abort(logger, "[CPU] - El algoritmo de CLOCK no encontro una victima disponible.");
    return -1;
}

int cache_buscar_victima_clock_modificado() {
    int vueltas = 0;

    // Ejecuta 2 veces las 2 pasadas, no se queda ejecutando infinitamente.
    while(vueltas < 2){
        // Primera pasada: buscando (0, 0)
        for (int i = 0; i < cache->cantidad_entradas; i++) {
            entrada_cache_t* entrada = &cache->entradas[cache->puntero_clock];

            if (!entrada->bit_presencia) {
                return cache->puntero_clock;
            }

            if (!entrada->bit_uso && !entrada->bit_modificado) {
                return cache->puntero_clock;
            }

            cache->puntero_clock = (cache->puntero_clock + 1) % cache->cantidad_entradas;
        }

        // Segunda pasada: buscando (0, 1)
        for (int i = 0; i < cache->cantidad_entradas; i++) {
            entrada_cache_t* entrada = &cache->entradas[cache->puntero_clock];

            if (!entrada->bit_uso && entrada->bit_modificado) {
                return cache->puntero_clock;
            }

            // Se reinicia el bit de uso como parte del algoritmo
            entrada->bit_uso = false;

            cache->puntero_clock = (cache->puntero_clock + 1) % cache->cantidad_entradas;
        }

        vueltas++;
    }

    log_error_and_abort(logger, "[CPU] - El algoritmo de CLOCK-M no encontro una victima disponible.");
    return -1;
}

bool cache_obtener_marco(uint32_t pid, uint32_t pagina, uint32_t * marco) {
    if(cache->habilitada) return false;
    
    for (int i = 0; i < cache->cantidad_entradas; i++) {
        entrada_cache_t * entrada = &cache->entradas[i];

        if(entrada->bit_presencia && entrada->pid == pid && entrada->pagina == pagina) {
            entrada->bit_uso = true;
            *marco = entrada->contenido;

            log_info(logger, "PID: %d - Cache Hit - Pagina: %d", pid, pagina);
            espero_retardo_cache();

            return true;
        }
    }

    log_info(logger, "PID: %d - Cache Miss - Pagina: %d", pid, pagina);
    espero_retardo_cache();

    return false;
}


void cache_guardar_marco(uint32_t pid, uint32_t pagina, uint32_t marco) {
    int posicion_libre = cache_buscar_espacio_libre();
    entrada_cache_t * victima = &cache->entradas[posicion_libre];

    if(posicion_libre == -1){
        posicion_libre = cache_buscar_victima();

        if (victima->bit_presencia && victima->bit_modificado) {
            char * victima_marco = int_a_cadena(victima->contenido);

            int escrito = memoria_escribir_marco(victima->pid, victima->pagina, victima_marco);
            free(victima_marco);

            if(escrito <= 0){
                log_error_and_abort(logger, "[CPU] - Error al escribir. PID: %d - Pagina: %d - Frame: %d", victima->pid, victima->pagina, victima->contenido);
            }

            log_info(logger, "PID: %d - Memory Update - Pagina: %d - Frame: %d", victima->pid, victima->pagina, victima->contenido);
        }
    }


    victima->pid = pid;
    victima->pagina = pagina;
    victima->contenido = marco;
    victima->bit_uso = true;
    victima->bit_modificado = false;
    victima->bit_presencia = true;

    cache->puntero_clock = (posicion_libre + 1) % cache->cantidad_entradas;

    log_info(logger, "PID: %d - Cache Add - Pagina: %d", pid, pagina);

    espero_retardo_cache();
}

void espero_retardo_cache() {
    usleep(cache->retardo * 1000);
}