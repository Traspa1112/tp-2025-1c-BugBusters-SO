#include <memoria.h>

bool ejecutar_memory_dump(pcb_t * proceso) {
    log_trace(logger, "## (%u) - Bloqueado por DUMP_MEMORY", proceso->pid);
    cambiar_estado_con_lock(proceso, BLOCKED);

    planificador_mediano_plazo.manejar_proceso_bloqueado(proceso);

    int socket_memoria = inicializar_conexion_memoria();
    t_buffer * buffer = buffer_create(sizeof(proceso->pid));
    buffer_add_uint32(buffer, proceso->pid);

    t_paquete * paquete = crear_paquete(SOLICITUD_MEMORY_DUMP, buffer);

    ssize_t bytes_enviados = enviar_paquete(socket_memoria, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {

        sem_wait_or_error(&(proceso->sem_hilo_suspension_iniciado));
        sem_wait_or_error(&(proceso->sem_hilo_suspension_seteado));
        mutex_lock_or_error(&(proceso->lock_condicion_bloqueado));
        proceso->cancelar_suspension = true;
        pthread_cond_signal(&(proceso->cond_bloqueado));
        mutex_unlock_or_error(&(proceso->lock_condicion_bloqueado));
        if (pthread_join(proceso->hilo_suspension, NULL) != 0) {
            log_error_and_abort(logger, "[KERNEL-PROCESOS] Error joineando el hilo de suspension. Error: %s", strerror(errno));
        }
        proceso->cancelar_suspension = false;

        log_error(logger, "[KERNEL-MEMORIA] Error al solicitar el memory dump del proceso [%d]", proceso->pid);
        cambiar_estado_con_lock(proceso, EXIT);
        planificador_largo_plazo.manejar_proceso_finalizado(proceso);
        return false;
    }

    t_paquete * paquete_recibido = recibir_paquete(socket_memoria);

    cerrar_conexion(socket_memoria);

    if (paquete_recibido->codigo_operacion != RESPUESTA_MEMORY_DUMP) {
        sem_wait_or_error(&(proceso->sem_hilo_suspension_iniciado));
        sem_wait_or_error(&(proceso->sem_hilo_suspension_seteado));
        mutex_lock_or_error(&(proceso->lock_condicion_bloqueado));
        proceso->cancelar_suspension = true;
        pthread_cond_signal(&(proceso->cond_bloqueado));
        mutex_unlock_or_error(&(proceso->lock_condicion_bloqueado));
        if (pthread_join(proceso->hilo_suspension, NULL) != 0) {
            log_error_and_abort(logger, "[KERNEL-PROCESOS] Error joineando el hilo de suspension. Error: %s", strerror(errno));
        }
        proceso->cancelar_suspension = false;

        log_error(
            logger,
            "[KERNEL-MEMORIA] Se ha recibido un código de operación inválido [%d] en la respuesta de la solicitud para el memory dump del proceso [%d]",
            (int)paquete_recibido->codigo_operacion,
            proceso->pid);
        destruir_paquete(paquete_recibido);
        cambiar_estado_con_lock(proceso, EXIT);
        planificador_largo_plazo.manejar_proceso_finalizado(proceso);
        return false;
    }

    uint32_t pid_recibido_memoria = buffer_read_uint32(paquete_recibido->buffer);
    if (proceso->pid != pid_recibido_memoria) {
        sem_wait_or_error(&(proceso->sem_hilo_suspension_iniciado));
        sem_wait_or_error(&(proceso->sem_hilo_suspension_seteado));
        mutex_lock_or_error(&(proceso->lock_condicion_bloqueado));
        proceso->cancelar_suspension = true;
        pthread_cond_signal(&(proceso->cond_bloqueado));
        mutex_unlock_or_error(&(proceso->lock_condicion_bloqueado));
        if (pthread_join(proceso->hilo_suspension, NULL) != 0) {
            log_error_and_abort(logger, "[KERNEL-PROCESOS] Error joineando el hilo de suspension. Error: %s", strerror(errno));
        }
        proceso->cancelar_suspension = false;

        log_error(
            logger,
            "[KERNEL-MEMORIA] El PID del proceso [%d] no coincide con el recibido de la memoria [%d]",
            proceso->pid,
            pid_recibido_memoria);
        cambiar_estado_con_lock(proceso, EXIT);
        planificador_largo_plazo.manejar_proceso_finalizado(proceso);
        // TODO: Revisar si deberiamos abortar ya que parece ser un error grave
        return false;
    }

    // TODO: Chequear qué hacemos con esto
    bool operacion_exitosa = buffer_read_uint8(paquete_recibido->buffer);
    destruir_paquete(paquete_recibido);

    if (!operacion_exitosa) {
        sem_wait_or_error(&(proceso->sem_hilo_suspension_iniciado));
        sem_wait_or_error(&(proceso->sem_hilo_suspension_seteado));
        mutex_lock_or_error(&(proceso->lock_condicion_bloqueado));
        proceso->cancelar_suspension = true;
        pthread_cond_signal(&(proceso->cond_bloqueado));
        mutex_unlock_or_error(&(proceso->lock_condicion_bloqueado));
        if (pthread_join(proceso->hilo_suspension, NULL) != 0) {
            log_error_and_abort(logger, "[KERNEL-PROCESOS] Error joineando el hilo de suspension. Error: %s", strerror(errno));
        }
        proceso->cancelar_suspension = false;

        cambiar_estado_con_lock(proceso, EXIT);
        planificador_largo_plazo.manejar_proceso_finalizado(proceso);
    } else {
        sem_wait_or_error(&(proceso->sem_hilo_suspension_iniciado));
        sem_wait_or_error(&(proceso->sem_hilo_suspension_seteado));
        mutex_lock_or_error(&(proceso->lock_estado));
        if (proceso->estado == BLOCKED) {
            mutex_lock_or_error(&(proceso->lock_condicion_bloqueado));
            proceso->cancelar_suspension = true;
            pthread_cond_signal(&(proceso->cond_bloqueado));
            mutex_unlock_or_error(&(proceso->lock_condicion_bloqueado));
            cambiar_estado(proceso, READY);
            mutex_unlock_or_error(&(proceso->lock_estado));

            if (pthread_join(proceso->hilo_suspension, NULL) != 0) {
                log_error_and_abort(logger, "[KERNEL-PROCESOS] Error joineando el hilo de suspension. Error: %s", strerror(errno));
            }
            proceso->cancelar_suspension = false;
            planificador_corto_plazo.manejar_proceso_listo(proceso);
        } else if (proceso->estado == SUSP_BLOCKED) {
            if (pthread_join(proceso->hilo_suspension, NULL) != 0) {
                log_error_and_abort(logger, "[KERNEL-PROCESOS] Error joineando el hilo de suspension. Error: %s", strerror(errno));
            }
            // Si está en SUSP_BLOCKED debe pasar a SUSP_READY
            cambiar_estado(proceso, SUSP_READY);
            mutex_unlock_or_error(&(proceso->lock_estado));
            (planificador_mediano_plazo.manejar_proceso_suspendido_listo)(proceso);
        }
    }
    return true;
}
