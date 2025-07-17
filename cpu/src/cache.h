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
int cache_buscar_victima();
int cache_buscar_victima_clock();
int cache_buscar_victima_clock_modificado();
bool cache_obtener_marco(uint32_t pid, uint32_t pagina, uint32_t * contenido);
void cache_guardar_marco(uint32_t pid, uint32_t pagina, uint32_t contenido);
void espero_retardo_cache();
void eliminar_entradas_cache();
bool escribir_en_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina, uint32_t desplazamiento, char * fuente_datos, uint32_t cantidad_datos);
bool escribir_pagina_completa_en_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina, char * fuente_datos);
char * leer_de_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina, uint32_t desplazamiento, uint32_t cantidad_datos);
bool leer_pagina_completa_de_cache_o_memoria_real(uint32_t pid, uint32_t nro_pagina);
#endif // #ifndef __CPU_MEMORIA_CACHE