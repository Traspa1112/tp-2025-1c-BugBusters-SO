#ifndef CPU_MMU_H_
#define CPU_MMU_H_

#include <stdint.h>
#include <utils/logs.h>
#include <utils/int.h>
#include <tlb.h>
#include <stdlib.h>
#include <math.h>

uint32_t obtener_marco(uint32_t pid, uint32_t direccion_logica, uint32_t* desplazamiento);

#endif // #ifndef CPU_MMU_H_