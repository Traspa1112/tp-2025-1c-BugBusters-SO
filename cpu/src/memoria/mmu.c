#include <memoria/memoria.h>
#include <memoria/mmu.h>
#include <memoria/cache.h>

static size_t cantidad_entradas;
static size_t cantidad_niveles;
static size_t tamanio_marco;

void inicializar_mmu(uint32_t cantidad_de_entradas, uint32_t cantidad_niveles, uint32_t tamanio_pagina, algoritmo_reemplazo_tlb_t algoritmo_reemplazo) {
    cantidad_entradas = cantidad_de_entradas;
    cantidad_niveles = cantidad_niveles;
    tamanio_pagina = tamanio_pagina;
    
    inicializar_tlb(cantidad_de_entradas, cantidad_niveles, tamanio_pagina, algoritmo_reemplazo);
}

static uint32_t obtener_numero_de_pagina(uint32_t direccion_logica)
{
    return (uint32_t)floor(direccion_logica / tamanio_marco);
}

static uint32_t obtener_desplazamiento(uint32_t direccion_logica)
{
    return (uint32_t)(direccion_logica % tamanio_marco);
}

static uint32_t entrada_tabla_nivel(char nivel, uint32_t pagina, size_t niveles, size_t entradas_tabla, size_t tamanio_pagina)
{
    uint32_t exponente = niveles - nivel;
    float base = pagina / tamanio_pagina;

    return (uint32_t)((uint32_t)floor(pow(base, exponente)) % entradas_tabla);
}

static uint32_t obtener_marco_memoria(uint32_t pid, uint32_t pagina, uint32_t direccion_logica)
{
    uint32_t* entradas = (uint32_t*)calloc(cantidad_niveles, sizeof(uint32_t));
    
    for(size_t nivel = 0; nivel < cantidad_niveles;nivel++)
    {
        entradas[nivel] = entrada_tabla_nivel(nivel, pagina, cantidad_niveles, cantidad_entradas, tamanio_marco);
    }

    uint32_t marco = memoria_obtener_marco(pid, entradas, cantidad_niveles);

    free(entradas);

    return marco;
}

uint32_t obtener_marco(uint32_t pid, uint32_t direccion_logica, uint32_t* desplazamiento)
{
    if(desplazamiento != NULL)
    {
        *desplazamiento = obtener_desplazamiento(direccion_logica);
    }

    uint32_t pagina = obtener_numero_de_pagina(direccion_logica);

    uint32_t marco;
    if (!cache_obtener_marco(pagina, &marco))
    {
        if (!tlb_obtener_marco(pagina, &marco))
        {
            marco = obtener_marco_memoria(pid, pagina, direccion_logica);
            tlb_guardar_marco(pagina, marco);
        }

        cache_guardar_marco(pagina, marco);
    }

    return marco;
}