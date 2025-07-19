#ifndef __CPU_MEMORIA_MMU_H
#define __CPU_MEMORIA_MMU_H

#include <cache.h>
#include <math.h>
#include <memoria_fisica.h>
#include <stdint.h>
#include <stdlib.h>
#include <tlb.h>
#include <utils/int.h>
#include <utils/logs.h>

extern uint32_t cantidad_niveles;
extern uint32_t tamanio_pagina;
extern uint32_t entradas_tabla;

uint32_t obtener_numero_de_pagina(uint32_t direccion_logica);
uint32_t obtener_desplazamiento(uint32_t direccion_logica);
uint32_t entrada_tabla_nivel(size_t nivel, uint32_t nro_pagina, size_t niveles, size_t entradas_tabla, size_t tamanio_pagina);
bool obtener_nro_marco(uint32_t pid, uint32_t nro_pagina, uint32_t * nro_marco);

void inicializar_mmu(uint32_t cantidad_niveles, uint32_t tamanio_pagina, uint32_t entradas_tabla);

#endif // #ifndef __CPU_MEMORIA_MMU_H