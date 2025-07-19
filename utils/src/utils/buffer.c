#include <stdlib.h>
#include <string.h>
#include <utils/buffer.h>
#include <utils/init.h>

t_buffer * buffer_create(uint32_t size) {
    t_buffer * buffer = malloc(sizeof(t_buffer));
    if (buffer == NULL) {
        log_error_and_abort(logger, "No hay memoria suficiente para crear el buffer");
    }
    buffer->size = size;
    buffer->offset = 0;
    if (size > 0) {
        buffer->stream = malloc(size);
        if (buffer->stream == NULL) {
            log_error_and_abort(logger, "No hay memoria suficiente para crear el stream necesario");
        }
    } else {
        buffer->stream = NULL;
    }
    return buffer;
}

void buffer_destroy(t_buffer * buffer) {
    if (buffer->size > 0) {
        free(buffer->stream);
    }
    free(buffer);
}

void buffer_add(t_buffer * buffer, void * data, uint32_t size) {
    memcpy(buffer->stream + buffer->offset, data, size);
    buffer->offset += size;
}

// TODO: Chequear que el offset más el size no supere el buffer->size para evitar el BOF
void buffer_read(t_buffer * buffer, void * data, uint32_t size) {
    memcpy(data, buffer->stream + buffer->offset, size);
    buffer->offset += size;
}

void buffer_add_uint32(t_buffer * buffer, uint32_t data) {
    buffer_add(buffer, &data, sizeof(uint32_t));
}

uint32_t buffer_read_uint32(t_buffer * buffer) {
    uint32_t data;
    buffer_read(buffer, &data, sizeof(uint32_t));
    return data;
}

void buffer_add_uint8(t_buffer * buffer, uint8_t data) {
    buffer_add(buffer, &data, sizeof(uint8_t));
}

uint8_t buffer_read_uint8(t_buffer * buffer) {
    uint8_t data;
    buffer_read(buffer, &data, sizeof(uint8_t));
    return data;
}

int buffer_calculate_string_size_on_buffer(char * string) {
    uint32_t length = strlen(string) + 1;
    length += sizeof(uint32_t);
    return length;
}

void buffer_add_string(t_buffer * buffer, char * string) {
    uint32_t length = strlen(string) + 1;
    buffer_add_uint32(buffer, length);
    buffer_add(buffer, string, length);
}

/*
Lee del buffer un string de tamaño indefinido. La longitud del string a leer será determinada con información del propio buffer.
@param buffer: t_buffer del que se obtendrá la información
@param length_output: (Opcional) Puntero a uint32_t donde la función escribirá la cantidad de bytes pertenecientes al char* devuelto. Este parametro es opcionar, en caso de no estar interesado por la cantidad de bytes enviar NULL y será ignorado.
*/
char * buffer_read_string(t_buffer * buffer, uint32_t * length_output) {
    int length = buffer_read_uint32(buffer);
    // Hacemos el parámetro length_output opcional.
    if (length_output != NULL) {
        *length_output = length;
    }
    char * string = malloc(length);
    if (string == NULL) {
        log_error_and_abort(logger, "[UTILS-BUFFER] No hay suficiente memoria para crear el string");
    }
    buffer_read(buffer, string, length);
    return string;
}