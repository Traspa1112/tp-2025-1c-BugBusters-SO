#include <math.h>
#include <memoria/memoria.h>
#include <utils/comunicaciones.h>

static int fd_memoria;

uint32_t cantidad_niveles;
uint32_t tamanio_pagina;
uint32_t entradas_por_tabla;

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

uint32_t memoria_obtener_marco(uint32_t pid, const uint32_t* const entradas_tabla_pagina, size_t cantidad_entradas)
{
    t_buffer* buffer = buffer_create(sizeof(uint32_t)* (1 + cantidad_entradas));
    buffer_add_uint32(buffer, pid);

    for(uint32_t nivel = 0; nivel < cantidad_entradas; nivel++)
    {
        buffer_add_uint32(buffer, entradas_tabla_pagina[nivel]);
    }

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

bool memoria_escribir(uint32_t pid, uint32_t direccion_fisica, const char* const datos) 
{
    uint32_t marco = direccion_fisica / tamanio_pagina;
    uint32_t desplazamiento = direccion_fisica % tamanio_pagina;

    t_buffer* buffer = buffer_create(sizeof(pid) + sizeof(marco) + sizeof(desplazamiento) + buffer_calculate_string_size_on_buffer((char *)datos));
    buffer_add_uint32(buffer, pid);
    buffer_add_uint32(buffer, marco);
    buffer_add_uint32(buffer, desplazamiento);
    buffer_add_string(buffer, (char *)datos);

    t_paquete * paquete = crear_paquete(SOLICITUD_ESCRITURA_USUARIO, buffer); // TODO: Revisar si es pagina completa o usuario
    ssize_t bytes_enviados = enviar_paquete(fd_memoria, paquete, 0);
    /* destruir_paquete(1) ya destruye el buffer internamente */
    destruir_paquete(paquete);
    paquete = NULL;
    buffer = NULL;
    if(bytes_enviados <= 0){
        log_error_and_abort(logger, "Error al enviar solicitud de escritura");
        return false;
    }

    paquete = recibir_paquete(fd_memoria);
    if(paquete == NULL){
        log_error_and_abort(logger, "Error al recibir la respuesta de escritura. PID=%d", pid);
        return false;
    }

    if (paquete->codigo_operacion != RESPUESTA_ESCRITURA_USUARIO){
        log_error_and_abort(logger, "Código de operación desconocido. PID=%d", pid);
        return false;
    }

    return true;
}

bool memoria_leer(uint32_t pid, uint32_t direccion_fisica, size_t length, char** datos)
{
    uint32_t marco = direccion_fisica / tamanio_pagina;
    uint32_t desplazamiento = direccion_fisica % tamanio_pagina;

    t_buffer* buffer = buffer_create(sizeof(pid) + sizeof(marco) + sizeof(desplazamiento) + sizeof(length));
    buffer_add_uint32(buffer, pid);
    buffer_add_uint32(buffer, marco);
    buffer_add_uint32(buffer, desplazamiento);
    buffer_add_uint32(buffer, length);

    t_paquete * paquete = crear_paquete(SOLICITUD_LECTURA_USUARIO, buffer); // TODO: Revisar si es pagina completa o usuario
    ssize_t bytes_enviados = enviar_paquete(fd_memoria, paquete, 0);
    /* destruir_paquete(1) ya destruye el buffer internamente */
    destruir_paquete(paquete);
    paquete = NULL;
    buffer = NULL;

    if(bytes_enviados <= 0){
        log_error_and_abort(logger, "Error al enviar solicitud de lectura");
        *datos = NULL;
        return false;
    }

    paquete = recibir_paquete(fd_memoria);
    if(paquete == NULL){
        log_error_and_abort(logger, "Error al recibir respuesta de lectura. PID=%d", pid);
        *datos = NULL;
        return false;
    }

    if (paquete->codigo_operacion != RESPUESTA_LECTURA_USUARIO){
        log_error_and_abort(logger, "Código de operación desconocido. PID=%d", pid);
        *datos = NULL;
        return false;
    }

    uint32_t tamanio_string = 0;
    char* linea = buffer_read_string(paquete->buffer, &tamanio_string);

    destruir_paquete(paquete);

    *datos = linea;
    return true;
}

void inicializar_memoria(const char* ip, const char* puerto)
{
    fd_memoria = crear_conexion((char*)ip, (char*)puerto);
    // No es necesario revisar el socket porque crear_conexion() asegura que 
    // el socket está conectado.

    t_buffer * buffer = buffer_create(0);

    t_paquete * paquete = crear_paquete(CONEXION_CPU_MEMORIA, buffer);
    ssize_t bytes_enviados = enviar_paquete(fd_memoria, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        // TODO Ver si hay que abortar
        log_error(logger, "Error al enviar el handshake a la memoria");
    }

    paquete = recibir_paquete(fd_memoria);
    if(paquete == NULL) 
    {
        log_error_and_abort(logger, "Error al recibir la respuesta de la memoria");
    }

    if (paquete->codigo_operacion != CONEXION_CPU_MEMORIA)
    {
        log_error_and_abort(logger, "Código de operación desconocido.");
    }

    cantidad_niveles = buffer_read_uint32(paquete->buffer);
    tamanio_pagina = buffer_read_uint32(paquete->buffer);
    entradas_por_tabla = buffer_read_uint32(paquete->buffer);

    destruir_paquete(paquete);
}
