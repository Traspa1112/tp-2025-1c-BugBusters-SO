#include <instrucciones.h>
#include <string.h>
#include <utils/logs.h>

instruccion_cpu_t instruccion_desde_string(char * nombre_instruccion) {
    if (strcasecmp("noop", nombre_instruccion) == 0) {
        return INSTR_NOOP;
    }

    if (strcasecmp("write", nombre_instruccion) == 0) {
        return INSTR_WRITE;
    }

    if (strcasecmp("read", nombre_instruccion) == 0) {
        return INSTR_READ;
    }

    if (strcasecmp("goto", nombre_instruccion) == 0) {
        return INSTR_GOTO;
    }

    if (strcasecmp("io", nombre_instruccion) == 0) {
        return INSTR_IO;
    }

    if (strcasecmp("init_proc", nombre_instruccion) == 0) {
        return INSTR_INIT_PROC;
    }

    if (strcasecmp("dump_memory", nombre_instruccion) == 0) {
        return INSTR_DUMP_MEMORY;
    }

    if (strcasecmp("exit", nombre_instruccion) == 0) {
        return INSTR_EXIT;
    }

    log_error_and_abort(logger, "[INSTRUCCIONES] Instrucción desconocida: %s", nombre_instruccion);
    return INSTR_EXIT;
}

const char * obtener_nombre_instruccion(instruccion_cpu_t instruccion) {
    switch (instruccion) {
    case INSTR_NOOP:
        return "NOOP";
    case INSTR_WRITE:
        return "WRITE";
    case INSTR_READ:
        return "READ";
    case INSTR_GOTO:
        return "GOTO";
    case INSTR_IO:
        return "IO";
    case INSTR_INIT_PROC:
        return "INIT_PROC";
    case INSTR_DUMP_MEMORY:
        return "DUMP_MEMORY";
    case INSTR_EXIT:
        return "EXIT";
    default: {
        log_error_and_abort(logger, "[INSTRUCCIONES] Instrucción desconocida: %d", instruccion);
        return NULL;
    }
    }
}

// TODO Ver si estas funciones son necesarias, no parecen ser utilizadas en ningun lado
static void * calcular_tamanio_argumentos(void * a1, void * a2) {
    size_t tamanio_argumento = strlen((char *)a2) + 1;
    return (void *)(a1 + tamanio_argumento);
}

static void * sumar_argumento(void * a1, void * a2) {
    size_t len = sprintf((char *)a1, "%s ", (char *)a2);
    return (void *)(a1 + len);
}

char * obtener_lista_argumentos(t_list * argumentos) {
    if (list_is_empty(argumentos)) {
        return strdup("");
    }

    size_t tamanio = (size_t)list_fold(argumentos, (void *)0, calcular_tamanio_argumentos) + 1;
    char * lista_argumentos = (char *)malloc(tamanio);
    list_fold(argumentos, (void *)lista_argumentos, sumar_argumento);
    return lista_argumentos;
}