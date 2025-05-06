#include <utils/comunicaciones.h>

/*
Recibe un uint16_t representando el valor numérico del código de operación y devuelve el valor casteado a `emun codigo_operacion`

> [!Warning] El código de operación debe ser enviado y recibido como un `uint16_t`, nunca el enum directamente ya que esto podría producir inconsistencias
*/
enum codigo_operacion recibir_codigo_operacion(int socket) {
    uint16_t operacion;

    size_t bytes = recv(socket, &operacion, sizeof(operacion), MSG_WAITALL);
    if (bytes <= 0) {
        close(socket);
        // TODO: Mejorar el logueo agregando información más detallada del error
        log_error_and_abort(logger, "Error o conexion cerrada");
    }
    return operacion;
}

char * recibir_string(int socket) {
    uint32_t largo_string;
    // TODO Ver si usamos un sizeof del uint o de la variable por si cambiamos el tipo de dato
    size_t bytes = recv(socket, &largo_string, sizeof(uint32_t), MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el largo del string");
    }
    char * string = malloc(largo_string);
    bytes = recv(socket, &string, largo_string, MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el string");
    }
    return string;
}

t_paquete * crear_paquete(enum codigo_operacion codigo_operacion, t_buffer * buffer) {
    t_paquete * paquete = malloc(sizeof(t_paquete));
    if (paquete == NULL) {
        log_error_and_abort(logger, "No hay memoria suficiente para crear el paquete");
    }
    paquete->codigo_operacion = codigo_operacion;
    paquete->buffer = buffer;
    return paquete;
}

void destruir_paquete(t_paquete * paquete) {
    buffer_destroy(paquete->buffer);
    free(paquete);
}

ssize_t enviar_paquete(int socket, t_paquete * paquete, int flags) {
    // Codigo Operación + tamaño buffer + buffer
    uint32_t tamanio_a_enviar = sizeof(uint16_t) + sizeof(uint32_t) + paquete->buffer->size;
    void * a_enviar = malloc(tamanio_a_enviar);
    if (a_enviar == NULL) {
        log_error_and_abort(logger, "No hay memoria suficiente para crear el stream a enviar");
    }
    uint32_t offset = 0;

    // Agrego una variable auxiliar para evitar problemas de MSBF vs LSBF al leer directamente los bytes
    uint16_t codigo_operacion = (uint16_t)paquete->codigo_operacion;
    memcpy(a_enviar + offset, &(codigo_operacion), sizeof(uint16_t));
    offset += sizeof(uint16_t);
    memcpy(a_enviar + offset, &(paquete->buffer->size), sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    ssize_t bytes_enviados = send(socket, a_enviar, tamanio_a_enviar, flags);
    free(a_enviar);
    return bytes_enviados;
}

t_paquete * recibir_paquete(socket) {
    t_paquete * paquete = malloc(sizeof(t_paquete));
    if (paquete == NULL) {
        log_error_and_abort(logger, "No hay memoria suficiente para crear el paquete");
    }

    paquete->codigo_operacion = recibir_codigo_operacion(socket);
    uint32_t tamanio_buffer;
    ssize_t bytes_recibidos = recv(socket, &tamanio_buffer, sizeof(uint32_t), MSG_WAITALL);
    if (bytes_recibidos <= 0) {
        // Acá no se puede usar `destruir_paquete` porque todavía no se inicializó el buffer
        free(paquete);
        return NULL;
    }

    paquete->buffer = buffer_create(tamanio_buffer);
    bytes_recibidos = recv(socket, &(paquete->buffer->stream), tamanio_buffer, MSG_WAITALL);
    if (bytes_recibidos <= 0) {
        destruir_paquete(paquete);
        return NULL;
    }

    return paquete;
}