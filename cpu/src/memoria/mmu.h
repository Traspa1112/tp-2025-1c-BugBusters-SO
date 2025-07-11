#ifndef __CPU_MEMORIA_MMU_H
#define __CPU_MEMORIA_MMU_H

#include <stdint.h>
#include <utils/logs.h>
#include <utils/int.h>
#include <memoria/tlb.h>
#include <stdlib.h>
#include <math.h>

uint32_t obtener_marco(uint32_t pid, uint32_t direccion_logica, uint32_t* desplazamiento);

#endif // #ifndef __CPU_MEMORIA_MMU_H