#ifndef __CPU_INSTRUCCIONES
#define __CPU_INSTRUCCIONES
#include <utils/buffer.h>
#include <commons/collections/list.h>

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
 * Lee el buffer y determina la instrucción a ejecutar.
 * 
 * @param   buffer          Buffer con el contenido de la memoria
 * @param   arg1            Puntero a una variable para almacenar los argumentos. 
 *                          Si el valor no es NULL, el invocador será responsable de llamar a list_destroy(1).
 * 
 * @return  Codigo de instrucción.
 * @throw   SIGABRT
 */
instruccion_cpu_t decodificar_instruccion(t_buffer* buffer, t_list** args);

#endif // #ifndef __CPU_INSTRUCCIONES