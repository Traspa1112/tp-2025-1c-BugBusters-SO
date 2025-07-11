#ifndef __CPU_MEMORIA_MMU_H
#define __CPU_MEMORIA_MMU_H

#include <stdint.h>
#include <utils/logs.h>
#include <utils/int.h>
#include <memoria/tlb.h>
#include <stdlib.h>
#include <math.h>

uint32_t obtener_direccion_fisica(uint32_t pid, uint32_t direccion_logica);

#endif // #ifndef __CPU_MEMORIA_MMU_H