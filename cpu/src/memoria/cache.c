#include <memoria/cache.h>

bool cache_obtener_marco(uint32_t pagina, uint32_t* marco)
{
    return false;
}

void cache_guardar_marco(uint32_t pagina, uint32_t marco)
{
    
}

cache_paginas_t * inicializar_cache(int cantidad, const char* algoritmo) {
    cache_paginas_t* cache = malloc(sizeof(cache_paginas_t));
    cache->cantidad_entradas = cantidad;
    cache->puntero_clock = 0;
    cache->habilitada = cantidad > 0;
    strcpy(cache->algoritmo, algoritmo);
    cache->entradas = calloc(cantidad, sizeof(entrada_cache_t));
    return cache;
}