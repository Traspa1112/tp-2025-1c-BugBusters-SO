#ifndef __CPU_MEMORIA_CACHE
#define __CPU_MEMORIA_CACHE

#include <memoria_fisica.h>
#include <mmu.h>
#include <stdbool.h>
#include <stdint.h>
#include <utils/int.h>
#include <utils/logs.h>

typedef enum {
    CACHE_CLOCK,
    CACHE_CLOCK_M
} algoritmo_reemplazo_cache_t;

typedef struct {
    uint32_t pid;
    uint32_t pagina;
    void * contenido;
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
entrada_cache_t * cache_buscar_victima();
entrada_cache_t * cache_buscar_victima_clock();
entrada_cache_t * cache_buscar_victima_clock_modificado();
entrada_cache_t * cache_obtener_entrada(uint32_t pid, uint32_t pagina);
void espero_retardo_cache();
void eliminar_entradas_cache();
bool escribir_en_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina, uint32_t desplazamiento, char * fuente_datos, uint32_t cantidad_datos);
bool escribir_pagina_completa_en_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina, char * fuente_datos);
char * leer_de_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina, uint32_t desplazamiento, uint32_t cantidad_datos);
char * leer_pagina_completa_de_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina);
#endif // #ifndef __CPU_MEMORIA_CACHE