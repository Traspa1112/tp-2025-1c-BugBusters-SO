#ifndef __CPU_MEMORIA_CACHE
#define __CPU_MEMORIA_CACHE

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    CACHE_CLOCK, CACHE_CLOCK_M
} algoritmo_reemplazo_cache_t;

bool cache_obtener_marco(uint32_t pagina, uint32_t* marco);
void cache_guardar_marco(uint32_t pagina, uint32_t marco);

#endif // #ifndef __CPU_MEMORIA_CACHE