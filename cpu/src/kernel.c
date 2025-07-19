#include <kernel.h>

sem_t sem_ejecucion_finalizada;

int socket_despachos = -1;
int socket_interrupciones = -1;

void inicializar_semaforos_kernel() {
    inicializar_semaforos_ciclo_ejecucion();
    sem_init_or_error(&sem_ejecucion_finalizada, 0, 0);
}

void procesar_despachos() {
    log_debug(logger, "[CPU-KERNEL-DESPACHOS] Se ha creado un hilo para manejar los despachos. Socket asociado: %d", socket_despachos);

    while (true) {
        t_paquete * solicitud_ejecucion = recibir_paquete(socket_despachos);

        if (solicitud_ejecucion == NULL) {
            log_error_and_abort(logger, "[CPU-KERNEL] Error al recibir la solicitud de ejecución");
        }

        if (solicitud_ejecucion->codigo_operacion != SOLICITUD_EJECUCION_CPU) {
            log_error_and_abort(logger, "[CPU-KERNEL] Codigo de operación inválido en la solicitud de ejecución. Se esperaba %d, se recibió %d", SOLICITUD_EJECUCION_CPU, solicitud_ejecucion->codigo_operacion);
        }
        uint32_t pid_solicitado = buffer_read_uint32(solicitud_ejecucion->buffer);
        uint32_t pc_solicitado = buffer_read_uint32(solicitud_ejecucion->buffer);
        destruir_paquete(solicitud_ejecucion);

        log_debug(logger, "[CPU-KERNEL] Se recibió una solicitud de ejecucion. PID: %d PC: %d", pid_solicitado, pc_solicitado);

        t_paquete * respuesta_ejecucion = ejecutar_proceso(pid_solicitado, pc_solicitado);
        enviar_paquete(socket_despachos, respuesta_ejecucion, 0);
        destruir_paquete(respuesta_ejecucion);
    }
}

void procesar_interrupciones() {
    log_debug(logger, "[CPU-KERNEL-INTERRUPCIONES] Se ha creado un hilo para manejar las interrupciones. Socket asociado: %d", socket_interrupciones);

    while (true) {
        t_paquete * peticion = recibir_paquete(socket_interrupciones);

        if (peticion == NULL) {
            log_error_and_abort(logger, "[CPU-KERNEL-INTERRUPCIONES] Error al recibir la solicitud de interrupción");
        }

        if (peticion->codigo_operacion != SOLICITUD_DESALOJO_PROCESO) {
            log_error_and_abort(logger, "[CPU-KERNEL-INTERRUPCIONES] Se recibió un codigo de operación inválido en el socket de interrupciones. Se esperaba %d, se recibió %d", SOLICITUD_DESALOJO_PROCESO, peticion->codigo_operacion);
        }
        int pid_solicitud = buffer_read_uint32(peticion->buffer);
        destruir_paquete(peticion);

        log_info(logger, "## Llega interrupción al puerto Interrupt");

        log_debug(logger, "[CPU-KERNEL] Se recibió una solicitud de ejecucion. PID: %d", pid_solicitud);

        int _pid_actual = pid_actual;
        if (pid_solicitud != _pid_actual) {
            log_warning(logger, "[CPU-KERNEL-INTERRUPCIONES] Se recibió una solicitud de interrupción pero no coincide con el PID que se encuentra ejecutando en este momento. PID actual: %d, PID recibido %d. Asumimos que se trata de un paquete rezagado, lo ignoraremos.", _pid_actual, pid_solicitud);
        } else {
            mutex_lock_or_error(&lock_flag_interrupcion_pendiente);
            interrupcion_pendiente = true;
            mutex_unlock_or_error(&lock_flag_interrupcion_pendiente);
            sem_wait_or_error(&sem_interrupcion_esperando_ser_atendida);

            // Informamos al kernel que la interrupción ya fue atendida
            t_buffer * buffer_respuesta = buffer_create(sizeof(uint32_t));
            buffer_add_uint32(buffer_respuesta, _pid_actual);
            t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_DESALOJO_PROCESO, buffer_respuesta);
            enviar_paquete(socket_interrupciones, paquete_respuesta, 0);
        }
    }
}