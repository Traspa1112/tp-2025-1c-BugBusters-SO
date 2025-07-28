#include <kernel.h>

int socket_despachos = -1;
int socket_interrupciones = -1;

void procesar_despachos() {
    log_debug(logger, "[CPU-KERNEL-DESPACHOS] Se ha creado un hilo para manejar los despachos. Socket asociado: %d", socket_despachos);

    while (true) {
        log_trace(logger, "[CPU-KERNEL-DESPACHOS] CPU Libre. Esperando una nueva instrucción del kernel. Socket asociado: %d", socket_despachos);
        t_paquete * solicitud_ejecucion = recibir_paquete(socket_despachos);

        if (solicitud_ejecucion == NULL) {
            log_error_and_abort(logger, "[CPU-KERNEL-DESPACHOS] Error al recibir la solicitud de ejecución. SOcket asociado: %d", socket_despachos);
        }

        if (solicitud_ejecucion->codigo_operacion == SHUTDOWN_CPU) {
            log_debug(logger, "[CPU-KERNEL-DESPACHOS] Se ha solicitado el shutdown del cpu por parte del kernel. Socket asociado: %d", socket_despachos);
            destruir_paquete(solicitud_ejecucion);
            break;
        }

        if (solicitud_ejecucion->codigo_operacion != SOLICITUD_EJECUCION_CPU) {
            log_error_and_abort(logger, "[CPU-KERNEL] Codigo de operación inválido en la solicitud de ejecución. Se esperaba %d, se recibió %d. Socket asociado:", SOLICITUD_EJECUCION_CPU, solicitud_ejecucion->codigo_operacion, socket_despachos);
        }
        uint32_t pid_solicitado = buffer_read_uint32(solicitud_ejecucion->buffer);
        uint32_t pc_solicitado = buffer_read_uint32(solicitud_ejecucion->buffer);
        destruir_paquete(solicitud_ejecucion);

        log_debug(logger, "[CPU-KERNEL] Se recibió una solicitud de ejecucion. PID: %d PC: %d", pid_solicitado, pc_solicitado);

        t_paquete * respuesta_ejecucion = ejecutar_proceso(pid_solicitado, pc_solicitado);
        enviar_paquete(socket_despachos, respuesta_ejecucion, 0);
        destruir_paquete(respuesta_ejecucion);
    }
    cerrar_conexion(socket_despachos);
}

void procesar_interrupciones() {
    log_debug(logger, "[CPU-KERNEL-INTERRUPCIONES] Se ha creado un hilo para manejar las interrupciones. Socket asociado: %d", socket_interrupciones);

    while (true) {
        t_paquete * peticion = recibir_paquete(socket_interrupciones);
        if (peticion == NULL) {
            log_error_and_abort(logger, "[CPU-KERNEL-INTERRUPCIONES] Error al recibir la solicitud de interrupción. Socket asociado: %d", socket_interrupciones);
        }

        if (peticion->codigo_operacion == SHUTDOWN_CPU) {
            log_debug(logger, "[CPU-KERNEL-INTERRUPCIONES] Se ha solicitado el shutdown del cpu por parte del kernel. Socket asociado: %d", socket_interrupciones);
            destruir_paquete(peticion);
            break;
        }

        if (peticion->codigo_operacion != SOLICITUD_DESALOJO_PROCESO) {
            log_error_and_abort(logger, "[CPU-KERNEL-INTERRUPCIONES] Se recibió un codigo de operación inválido en el socket de interrupciones. Se esperaba %d, se recibió %d", SOLICITUD_DESALOJO_PROCESO, peticion->codigo_operacion);
        }
        int pid_solicitud = buffer_read_uint32(peticion->buffer);
        destruir_paquete(peticion);

        log_info(logger, "## Llega interrupción al puerto Interrupt");

        log_debug(logger, "[CPU-KERNEL] Se recibió una solicitud de interrupción. PID: %d", pid_solicitud);

        // Bloqueamos hasta responder al CPU para evitar que el ciclo de instrucciones devuelva antes que la confirmación de la interrupción
        mutex_lock_or_error(&lock_queue_interrupciones_pendientes);
        uint32_t * pid_solicitud_encolada = malloc(sizeof(uint32_t));
        if (pid_solicitud_encolada == NULL) {
            log_error_and_abort(logger, "[CPU-KERNEL] No hay memoria suficiente para crear las estructuras necesarias");
        }
        *pid_solicitud_encolada = pid_solicitud;
        queue_push(interrupciones_pendientes, pid_solicitud_encolada);
        mutex_unlock_or_error(&lock_queue_interrupciones_pendientes);

        // Informamos al kernel que la interrupción ya fue atendida
        t_buffer * buffer_respuesta = buffer_create(sizeof(uint32_t) + sizeof(uint8_t));
        buffer_add_uint32(buffer_respuesta, pid_solicitud);
        buffer_add_uint8(buffer_respuesta, 1);
        log_trace(logger, "[CPU-KERNEL] Enviando confirmación al kernel sobre la solicitud de desalojo del PID %d", pid_solicitud);
        t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_DESALOJO_PROCESO, buffer_respuesta);
        enviar_paquete(socket_interrupciones, paquete_respuesta, 0);
        log_trace(logger, "[CPU-KERNEL] Confirmación de interrupción para el PID %d enviada al kernel", pid_solicitud);
        destruir_paquete(paquete_respuesta);
    }
    cerrar_conexion(socket_interrupciones);
}