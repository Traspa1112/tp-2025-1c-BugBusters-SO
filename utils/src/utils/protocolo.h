#ifndef UTILS_PROTOCOLO_H_
#define UTILS_PROTOCOLO_H_

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum codigo_operacion {
    CONEXION_IO,
    CONEXION_CPU,
    INTERRUPCION,
    CONEXION_MEMORIA,
    CONEXION_KERNEL,
    SOLICITUD_IO,
    RESPUESTA_IO
};

typedef struct {
    uint32_t size;
    uint32_t offset;
    void * stream;
} t_buffer;

typedef struct {
    enum codigo_operacion codigo_operacion;
    t_buffer * buffer;
} t_paquete;

t_buffer * buffer_create(uint32_t size);
void buffer_destroy(t_buffer * buffer);

void buffer_add(t_buffer * buffer, void * data, uint32_t size);
void buffer_read(t_buffer * buffer, void * data, uint32_t size);

void buffer_add_uint32(t_buffer * buffer, uint32_t data);
uint32_t buffer_read_uint32(t_buffer * buffer);

void buffer_add_uint8(t_buffer * buffer, uint8_t data);
uint8_t buffer_read_uint8(t_buffer * buffer);

void buffer_add_string(t_buffer * buffer, char * string);
char * buffer_read_string(t_buffer * buffer, uint32_t * length);

#endif