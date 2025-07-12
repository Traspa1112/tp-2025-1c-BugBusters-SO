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
    int vueltas = 0;

    while (vueltas < 2 * cache->cantidad_entradas) {
        entrada_cache_t * entrada = &cache->entradas[cache->puntero_clock];

        if (!entrada->bit_presencia) {
            return cache->puntero_clock;
        }

        if (cache->algoritmo_reemplazo == CACHE_CLOCK) {
            if(!entrada->bit_uso){
                break;
            }

            entrada->bit_uso = false;
        }else if (cache->algoritmo_reemplazo == CACHE_CLOCK_M) {
            if(!entrada->bit_uso && !entrada->bit_modificado){
                break;
            }

            entrada->bit_uso = false;
        }

        cache->puntero_clock = (cache->puntero_clock + 1) % cache->cantidad_entradas;
        vueltas++;
    }

    return cache->puntero_clock;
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