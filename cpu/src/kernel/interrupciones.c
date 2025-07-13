#include <kernel/interrupciones.h>


void * procesar_interrupciones(void * _) {
    log_debug(logger, "[CPU-KERNEL-INTERRUPCIONES] Se ha creado un hilo para manejar las interrupciones. Socket asociado: %d", socket_interrupciones);

    while (true) {
        t_paquete * peticion = recibir_paquete(socket_interrupciones);
        if(peticion->codigo_operacion != SOLICITUD_DESALOJO_PROCESO){
            log_error_and_abort(logger, "[CPU-KERNEL-INTERRUPCIONES] Se recibió un codigo de operación inválido en el socket de interrupciones. Se esperaba %d, se recibió %d", SOLICITUD_DESALOJO_PROCESO, peticion->codigo_operacion);
        }
        int pid_solicitud = buffer_read_uint32(peticion->buffer);
        destruir_paquete(peticion);

        int _pid_actual = pid_actual
        if(pid_solicitud != _pid_actual){
            log_warning(logger, "[CPU-KERNEL-INTERRUPCIONES] Se recibió una solicitud de interrupción pero no coincide con el PID que se encuentra ejecutando en este momento. PID actual: %d, PID recibido %d. Asumimos que se trata de un paquete rezagado, lo ignoraremos.", _pid_actual, pid_solicitud);
        }else{
            mutex_lock_or_error(&lock_flag_interrupcion_pendiente);
            interrupcion_pendiente = true;
            mutex_unlock_or_error(&lock_flag_interrupcion_pendiente);
            sem_wait_or_error(&interrupcion_pendiente);

            //Informamos al kernel que la interrupción ya fue atendida
            t_buffer * buffer_respuesta = buffer_create(sizeof(uint32_t));
            buffer_add_uint32(buffer_respuesta, _pid_actual);
            t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_DESALOJO_PROCESO, buffer_respuesta);
            enviar_paquete(socket_interrupciones, paquete_respuesta, 0);
        }
    }
}