#include <string.h>
#include <instrucciones.h>
#include <utils/logs.h>

static instruccion_cpu_t instruccion_obtener_desde_buffer(t_buffer* buffer)
{
    uint32_t largo_nombre;
    char* nombre_instruccion = buffer_read_string(buffer, &largo_nombre);
    if(nombre_instruccion == NULL)
    {
        log_error_and_abort(logger, "No se pudo obtener el nombre de la instruccion a ejecutar");
    }

    if(strncasecmp("noop", nombre_instruccion, (size_t)largo_nombre) == 0)
    {
        return INSTR_NOOP;
    }

    if(strncasecmp("write", nombre_instruccion, (size_t)largo_nombre) == 0)
    {
        return INSTR_WRITE;
    }

    if(strncasecmp("read", nombre_instruccion, (size_t)largo_nombre) == 0)
    {
        return INSTR_READ;
    }

    if(strncasecmp("goto", nombre_instruccion, (size_t)largo_nombre) == 0)
    {
        return INSTR_GOTO;
    }

    if(strncasecmp("io", nombre_instruccion, (size_t)largo_nombre) == 0)
    {
        return INSTR_IO;
    }

    if(strncasecmp("init_proc", nombre_instruccion, (size_t)largo_nombre) == 0)
    {
        return INSTR_INIT_PROC;
    }

    if(strncasecmp("dump_memory", nombre_instruccion, (size_t)largo_nombre) == 0)
    {
        return INSTR_DUMP_MEMORY;
    }

    if(strncasecmp("exit", nombre_instruccion, (size_t)largo_nombre) == 0)
    {
        return INSTR_EXIT;
    }

    log_error_and_abort(logger, "Instrucción desconocida: %s", nombre_instruccion);
    return INSTR_EXIT;
}

static t_list* instrucciones_decodificar_write(t_buffer* buffer)
{
    t_list* argumentos = list_create();

    uint32_t direccion = buffer_read_uint32(buffer);

    uint32_t tamanio_datos;
    char* datos = buffer_read_string(buffer, &tamanio_datos);
    
    char* argumento_dato = (char*)malloc(tamanio_datos + 1);
    if(argumento_dato == NULL)
    {
        log_error_and_abort(logger, "No se pudo inicializar espacio para la variable de datos en instrucción WRITE");
    }

    strncpy(argumento_dato, datos, (size_t)(tamanio_datos + 1));

    list_add(argumentos, (void*)direccion);
    list_add(argumentos, (void*)argumento_dato);

    return argumentos;
}

static t_list* instrucciones_decodificar_read(t_buffer* buffer)
{
    t_list* argumentos = list_create();

    uint32_t direccion = buffer_read_uint32(buffer);
    uint32_t tamanio_datos = buffer_read_uint32(buffer);
    
    list_add(argumentos, (void*)direccion);
    list_add(argumentos, (void*)tamanio_datos);

    return argumentos;
}

static t_list* instrucciones_decodificar_goto(t_buffer* buffer)
{
    t_list* argumentos = list_create();

    uint32_t pc = buffer_read_uint32(buffer);
    
    list_add(argumentos, (void *)pc);

    return argumentos;
}

static t_list* instrucciones_decodificar_io(t_buffer* buffer)
{
    t_list* argumentos = list_create();

    uint32_t tamanio_datos;
    char* dispositivo = buffer_read_string(buffer, &tamanio_datos);
    
    char* nombre_dispositivo = (char*)malloc(tamanio_datos + 1);
    if(nombre_dispositivo == NULL)
    {
        log_error_and_abort(logger, "No se pudo inicializar espacio para la variable de datos en instrucción IO");
    }

    strncpy(nombre_dispositivo, dispositivo, (size_t)(tamanio_datos + 1));
    list_add(argumentos, (void*)nombre_dispositivo);

    uint32_t tiempo_io = buffer_read_uint32(buffer);
    list_add(argumentos, (void*)tiempo_io);

    return argumentos;
}

static t_list* instrucciones_decodificar_init_process(t_buffer* buffer)
{
    t_list* argumentos = list_create();

    uint32_t tamanio_datos;
    char* datos = buffer_read_string(buffer, &tamanio_datos);
    
    char* nombre_archivo = (char*)malloc(tamanio_datos + 1);
    if(nombre_archivo == NULL)
    {
        log_error_and_abort(logger, "No se pudo inicializar espacio para la variable de datos en instrucción INIT_PROC");
    }

    strncpy(nombre_archivo, datos, (size_t)(tamanio_datos + 1));
    list_add(argumentos, (void*)nombre_archivo);

    uint32_t tamanio_proceso = buffer_read_uint32(buffer);
    list_add(argumentos, (void*)tamanio_proceso);

    return argumentos;
}

instruccion_cpu_t decodificar_instruccion(t_buffer* buffer, t_list** args)
{
    if(buffer == NULL)
    {
        log_error_and_abort(logger, "No se puede decodificar la instrucción: el buffer está vacio");
    }

    instruccion_cpu_t instruccion = instruccion_obtener_desde_buffer(buffer);
    switch (instruccion)
    {
    case INSTR_WRITE:
        if(args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }

        *args = instrucciones_decodificar_write(buffer);
        break;

    case INSTR_READ:
        if(args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }

        *args = instrucciones_decodificar_read(buffer);
        break;

    case INSTR_GOTO:
        if(args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }

        *args = instrucciones_decodificar_goto(buffer);
        break;

    case INSTR_IO:
        if(args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }

        *args = instrucciones_decodificar_io(buffer);
        break;

    case INSTR_INIT_PROC:
        if(args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }
        *args = instrucciones_decodificar_init_process(buffer);
        break;
    
    default:
        if(args != NULL)
        {
            *args = NULL;
        }
        break;
    }
    
    return instruccion;
}