#include <utils/comunicaciones.h>

/*
Recibe un uint16_t representando el valor numérico del código de operación y devuelve el valor casteado a `emun codigo_operacion`

> [!Warning] El código de operación debe ser enviado y recibido como un `uint16_t`, nunca el enum directamente ya que esto podría producir inconsistencias
*/
enum codigo_operacion recibir_codigo_operacion(int socket){
    uint16_t operacion;
    
    size_t bytes = recv(*socket, &operacion, sizeof(operacion), MSG_WAITALL);
    if (bytes <= 0) {
        close(socket);
        //TODO: Mejorar el logueo agregando información más detallada del error
        log_error_and_abort(logger, "Error o conexion cerrada");
    }
    return operacion;
}

void enviar_codigo_operacion(int socket, enum codigo_operacion operacion){

}