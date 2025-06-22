#ifndef __CPU_MEMORIA_MMU_H
#define __CPU_MEMORIA_MMU_H

#include <stdint.h>
#include <utils/logs.h>
#include <utils/int.h>
#include <memoria/tlb.h>
#include <stdlib.h>

char * obtener_direccion_fisica(int pid, char * direccion_logica);

#endif // #ifndef __CPU_MEMORIA_MMU_H