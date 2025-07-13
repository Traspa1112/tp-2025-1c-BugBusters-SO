#include <kernel/despachos.h>


void * procesar_despachos(void * _) {
    log_debug(logger, "[CPU-KERNEL-DESPACHOS] Se ha creado un hilo para manejar los despachos. Socket asociado: %d", socket_despachos);

    while (true) {
        t_paquete * solicitud_ejecucion = recibir_paquete(socket_despachos);
        if(solicitud_ejecucion->codigo_operacion != SOLICITUD_EJECUCION_CPU){
            log_error_and_abort(logger, "[CPU-KERNEL] Codigo de operación inválido en la solicitud de ejecución. Se esperaba %d, se recibió %d", SOLICITUD_EJECUCION_CPU, solicitud_ejecucion->codigo_operacion);
        }

        destruir_paquete(solicitud_ejecucion);
        // TODO: Imkementar
    }
}