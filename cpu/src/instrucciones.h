#ifndef __CPU_INSTRUCCIONES
#define __CPU_INSTRUCCIONES
#include <commons/collections/list.h>
#include <utils/buffer.h>

typedef enum {
    INSTR_NOOP,
    INSTR_WRITE,
    INSTR_READ,
    INSTR_GOTO,
    INSTR_IO,
    INSTR_INIT_PROC,
    INSTR_DUMP_MEMORY,
    INSTR_EXIT,
} instruccion_cpu_t;

/**
 * Obtiene el nombre de la instruccion
 *
 * @param   instruccion     Instruccion a obtener el nombre.
 *
 * @return  Puntero constante al nombre de la instrucción.
 */
const char * obtener_nombre_instruccion(instruccion_cpu_t instruccion);

instruccion_cpu_t instruccion_desde_string(char * nombre_instruccion);

#endif // #ifndef __CPU_INSTRUCCIONES