#include <memoria/memoria.h>
#include <utils/comunicaciones.h>

static int fd_memoria;

bool memoria_obtener_instruccion(uint32_t pc, t_buffer** instruccion)
{
    t_buffer* buffer = buffer_create(sizeof(uint32_t));
    buffer_add_uint32(buffer, pc);

    t_paquete* paquete = crear_paquete(SOLICITUD_NUEVA_INSTRUCCION, buffer);
    ssize_t enviados = enviar_paquete(fd_memoria, paquete, 0);
    /* destruir_paquete(1) ya destruye el buffer internamente */
    destruir_paquete(paquete);
    paquete = NULL;
    buffer = NULL;
    if(enviados <= 0)
    {
        log_error(logger, "Error al enviar solicitud de pedido de instrucción");
        *instruccion = NULL;
        return false;
    }

    paquete = recibir_paquete(fd_memoria);
    if(paquete == NULL) 
    {
        log_error(logger, "Error al recibir la próxima instrucción. PC=%d", pc);
        *instruccion = NULL;
        return false;
    }

    if (paquete->codigo_operacion != RESPUESTA_NUEVA_INSTRUCCION)
    {
        log_error(logger, "Código de operación desconocido. PC=%d", pc);
        *instruccion = NULL;
        return false;
    }
    
    uint32_t tamanio_string = 0;
    char* linea = buffer_read_string(paquete->buffer, &tamanio_string);
    buffer = buffer_create(sizeof(char) * (tamanio_string + 1));
    buffer_add_string(buffer, linea);

    destruir_paquete(paquete);

    *instruccion = buffer;
    return true;
}

void inicializar_memoria(const char* ip, const char* puerto)
{
    fd_memoria =  crear_conexion((char*)ip, (char*)puerto);
    // No es necesario revisar el socket porque crear_conexion() asegura que 
    // el socket está conectado.
}

uint32_t memoria_acceso_tabla_paginas(uint32_t pid)
{
    t_buffer* buffer = buffer_create(sizeof(uint32_t));
    buffer_add_uint32(buffer, pid);

    t_paquete* paquete = crear_paquete(SOLICITUD_ACCESO_TABLA_PAGINAS, buffer);
    ssize_t enviados = enviar_paquete(fd_memoria, paquete, 0);
    /* destruir_paquete(1) ya destruye el buffer internamente */
    destruir_paquete(paquete);
    paquete = NULL;
    buffer = NULL;
    if(enviados <= 0)
    {
        log_error_and_abort(logger, "Error al enviar solicitud de acceso a tabla de paginas");
    }

    paquete = recibir_paquete(fd_memoria);
    if(paquete == NULL) 
    {
        log_error_and_abort(logger, "Error al recibir el frame solicitado. PID=%d", pid);
    }

    if (paquete->codigo_operacion != RESPUESTA_ACCESO_TABLA_PAGINAS)
    {
        log_error_and_abort(logger, "Código de operación desconocido. PID=%d", pid);
    }

    uint32_t frame = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);
    return frame;
}