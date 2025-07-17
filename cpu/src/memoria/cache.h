#ifndef __CPU_MEMORIA_CACHE
#define __CPU_MEMORIA_CACHE

#include <stdbool.h>
#include <stdint.h>
#include <utils/logs.h>
#include <utils/int.h>
#include <memoria/memoria.h>

typedef enum {
    CACHE_CLOCK, CACHE_CLOCK_M
} algoritmo_reemplazo_cache_t;


typedef struct {
    uint32_t pid;
    uint32_t pagina;
    uint32_t contenido;
    bool bit_uso;
    bool bit_modificado;
    bool bit_presencia;
} entrada_cache_t;

typedef struct {
    entrada_cache_t * entradas;
    uint32_t cantidad_entradas;
    algoritmo_reemplazo_cache_t algoritmo_reemplazo;
    int puntero_clock;
    bool habilitada;
    uint32_t retardo;
} cache_t;

void inicializar_cache(uint32_t cantidad_entradas, algoritmo_reemplazo_cache_t algoritmo_reemplazo, uint32_t retardo);
int cache_buscar_victima();
int cache_buscar_victima_clock();
int cache_buscar_victima_clock_modificado();
bool cache_obtener_marco(uint32_t pid, uint32_t pagina, uint32_t * contenido);
void cache_guardar_marco(uint32_t pid, uint32_t pagina, uint32_t contenido);
void espero_retardo_cache();

#endif // #ifndef __CPU_MEMORIA_CACHE