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

char *recibir_string(int socket) {
    uint32_t largo_string;
    // TODO Ver si usamos un sizeof del uint o de la variable por si cambiamos el tipo de dato
    size_t bytes = recv(socket, &largo_string, sizeof(uint32_t), MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el largo del string");
    }
    char *string = malloc(largo_string);
    bytes = recv(socket, &string, largo_string, MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el string");
    }
    return string;
}

void enviar_codigo_operacion(int socket, enum codigo_operacion operacion) {
    // TODO: Implementar
}