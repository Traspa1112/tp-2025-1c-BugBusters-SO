#include <string.h>
#include <instrucciones.h>
#include <utils/logs.h>

static instruccion_cpu_t instruccion_desde_string(char *nombre_instruccion)
{
    if (strcasecmp("noop", nombre_instruccion) == 0)
    {
        return INSTR_NOOP;
    }

    if (strcasecmp("write", nombre_instruccion) == 0)
    {
        return INSTR_WRITE;
    }

    if (strcasecmp("read", nombre_instruccion) == 0)
    {
        return INSTR_READ;
    }

    if (strcasecmp("goto", nombre_instruccion) == 0)
    {
        return INSTR_GOTO;
    }

    if (strcasecmp("io", nombre_instruccion) == 0)
    {
        return INSTR_IO;
    }

    if (strcasecmp("init_proc", nombre_instruccion) == 0)
    {
        return INSTR_INIT_PROC;
    }

    if (strcasecmp("dump_memory", nombre_instruccion) == 0)
    {
        return INSTR_DUMP_MEMORY;
    }

    if (strcasecmp("exit", nombre_instruccion) == 0)
    {
        return INSTR_EXIT;
    }

    log_error_and_abort(logger, "Instrucción desconocida: %s", nombre_instruccion);
    return INSTR_EXIT;
}

static t_list *instrucciones_decodificar_write(const char *const direccion, const char *const datos)
{
    if (direccion == NULL || datos == NULL)
    {
        log_error_and_abort(logger, "Instrucción inválida: datos faltantes");
    }

    char *copia_dirección = strdup(direccion);
    if (copia_dirección == NULL)
    {
        log_error_and_abort(logger, "Error al reservar memoria para la dirección");
    }

    t_list *argumentos = list_create();
    list_add(argumentos, (void *)copia_dirección);

    char *copia_datos = strdup(datos);
    if (copia_datos == NULL)
    {
        log_error_and_abort(logger, "Error al reservar memoria para la copia de los datos");
    }
    list_add(argumentos, (void *)copia_datos);

    return argumentos;
}

static t_list *instrucciones_decodificar_read(const char *const direccion, const char *const tamanio_datos)
{
    if (direccion == NULL || tamanio_datos == NULL)
    {
        log_error_and_abort(logger, "Instrucción inválida: datos faltantes");
    }

    char *copia_dirección = strdup(direccion);
    if (copia_dirección == NULL)
    {
        log_error_and_abort(logger, "Error al reservar memoria para la dirección");
    }

    t_list *argumentos = list_create();
    list_add(argumentos, (void *)copia_dirección);

    char *copia_tamanio_datos = strdup(tamanio_datos);
    if (copia_tamanio_datos == NULL)
    {
        list_destroy(argumentos);
        log_error_and_abort(logger, "Error al reservar memoria para la dirección");
    }
    list_add(argumentos, (void *)copia_tamanio_datos);

    return argumentos;
}

static t_list *instrucciones_decodificar_goto(const char *const pc)
{
    if (pc == NULL)
    {
        log_error_and_abort(logger, "Instrucción inválida: datos faltantes");
    }

    char *copia_pc = strdup(pc);
    if (copia_pc == NULL)
    {
        log_error_and_abort(logger, "Error al reservar memoria para la dirección");
    }

    t_list *argumentos = list_create();
    list_add(argumentos, (void *)copia_pc);

    return argumentos;
}

static t_list *instrucciones_decodificar_io(const char *const nombre_dispositivo, const char *const tiempo_io)
{
    if (nombre_dispositivo == NULL || tiempo_io == NULL)
    {
        log_error_and_abort(logger, "Instrucción inválida: datos faltantes");
    }

    char *copia_dispositivo = strdup(nombre_dispositivo);
    if (copia_dispositivo == NULL)
    {
        log_error_and_abort(logger, "No se pudo inicializar espacio para la variable de datos en instrucción IO");
    }
    t_list *argumentos = list_create();
    list_add(argumentos, (void *)copia_dispositivo);

    char *copia_tiempo_io = strdup(tiempo_io);
    if (copia_tiempo_io == NULL)
    {
        list_destroy(argumentos);
        log_error_and_abort(logger, "No se pudo inicializar espacio para la variable de datos en instrucción IO");
    }

    list_add(argumentos, (void *)copia_tiempo_io);

    return argumentos;
}

static t_list *instrucciones_decodificar_init_process(const char *const nombre_archivo, const char *const tamanio_proceso)
{
    if (nombre_archivo == NULL || tamanio_proceso == NULL)
    {
        log_error_and_abort(logger, "Instrucción inválida: datos faltantes");
    }

    char *copia_nombre_archivo = strdup(nombre_archivo);
    if (copia_nombre_archivo == NULL)
    {
        log_error_and_abort(logger, "No se pudo inicializar espacio para la variable de nombre de archivo en instrucción INIT_PROC");
    }
    t_list *argumentos = list_create();
    list_add(argumentos, (void *)copia_nombre_archivo);

    char *copia_tamanio_proceso = strdup(tamanio_proceso);
    if (copia_tamanio_proceso == NULL)
    {
        log_error_and_abort(logger, "No se pudo inicializar espacio para la variable de tamaño de proceso en instrucción INIT_PROC");
    }
    list_add(argumentos, (void *)copia_tamanio_proceso);

    return argumentos;
}

instruccion_cpu_t decodificar_instruccion(t_buffer *buffer, t_list **args)
{
    if (buffer == NULL)
    {
        log_error_and_abort(logger, "No se puede decodificar la instrucción: el buffer está vacio");
    }

    uint32_t largo_linea;
    char *linea = buffer_read_string(buffer, &largo_linea);
    if (linea == NULL)
    {
        log_error_and_abort(logger, "No se pudo obtener el nombre de la instruccion a ejecutar");
    }

    char *nombre_instruccion = strtok(linea, " ");
    if (nombre_instruccion == NULL)
    {
        /* No hay separadores, no hay argumentos */
        nombre_instruccion = linea;
    }

    instruccion_cpu_t instruccion = instruccion_desde_string(nombre_instruccion);
    switch (instruccion)
    {
    case INSTR_WRITE:
    {
        if (args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }

        char *direccion = strtok(NULL, " ");
        char *datos = strtok(NULL, " ");

        *args = instrucciones_decodificar_write(direccion, datos);
        break;
    }

    case INSTR_READ:
    {
        if (args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }

        char *direccion = strtok(NULL, " ");
        char *tamanio_datos = strtok(NULL, " ");

        *args = instrucciones_decodificar_read(direccion, tamanio_datos);
        break;
    }

    case INSTR_GOTO:
    {
        if (args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }

        char *pc = strtok(NULL, " ");
        *args = instrucciones_decodificar_goto(pc);
        break;
    }

    case INSTR_IO:
    {
        if (args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }

        char *nombre_dispositivo = strtok(NULL, " ");
        char *tiempo_io = strtok(NULL, " ");
        *args = instrucciones_decodificar_io(nombre_dispositivo, tiempo_io);
        break;
    }

    case INSTR_INIT_PROC:
    {
        if (args == NULL)
        {
            log_error_and_abort(logger, "Imposible obtener argumentos sin una lista disponible");
        }
        char *nombre_archivo = strtok(NULL, " ");
        char *tamanio_proceso = strtok(NULL, " ");
        *args = instrucciones_decodificar_init_process(nombre_archivo, tamanio_proceso);
        break;
    }

    default:
    {
        if (args != NULL)
        {
            *args = NULL;
        }
        break;
    }
    }

    free(linea);

    return instruccion;
}

char* obtener_nombre_instruccion(instruccion_cpu_t instruccion)
{
    char* nombre_instruccion = "";
    switch (instruccion)
    {
    case INSTR_NOOP:
        nombre_instruccion = "NOOP";
        break;
    case INSTR_WRITE:
        nombre_instruccion = "WRITE";
        break;
    case INSTR_READ:
        nombre_instruccion = "READ";
        break;
    case INSTR_GOTO:
        nombre_instruccion = "GOTO";
        break;
    case INSTR_IO:
        nombre_instruccion = "IO";
        break;
    case INSTR_INIT_PROC:
        nombre_instruccion = "INIT_PROC";
        break;
    case INSTR_DUMP_MEMORY:
        nombre_instruccion = "DUMP_MEMORY";
        break;
    case INSTR_EXIT:
        nombre_instruccion = "EXIT";
        break;                                        
    }

    return nombre_instruccion;
}

static void* calcular_tamanio_argumentos(void* a1, void* a2)
{
    size_t tamanio_argumento = strlen((char*)a2) + 1;
    return (void*)(a1 + tamanio_argumento);
}

static void* sumar_argumento(void* a1, void* a2)
{
    size_t len = sprintf((char*)a1, "%s ", (char*)a2);
    return (void*)(a1 + len);
}

char* obtener_lista_argumentos(t_list* argumentos)
{
    if(list_is_empty(argumentos)) {
        return strdup("");
    }

    size_t tamanio = (size_t)list_fold(argumentos, (void*)0, calcular_tamanio_argumentos) + 1;
    char *lista_argumentos = (char *)malloc(tamanio);
    list_fold(argumentos, (void*)lista_argumentos, sumar_argumento);
    return lista_argumentos;
}