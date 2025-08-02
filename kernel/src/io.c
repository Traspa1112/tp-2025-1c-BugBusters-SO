#include <io.h>

t_dictionary * modulos_io;
pthread_mutex_t lock_modulos_io;

void init_io() {
    modulos_io = dictionary_create();
    if (pthread_mutex_init(&lock_modulos_io, NULL) != 0) {
        log_error_and_abort(logger, "[KERNEL-IO]: Se ha producido un error al inicializar el mutex_lock para el diccionario de modulos. Error: %s", strerror(errno));
    }
}

void _liberar_instancia(instancia_io_t * instancia) {
    instancia->estado = LIBRE;
    sem_post_or_error(&(instancia->modulo->sem_instancias_disponibles));
}

void _enviar_proceso_a_exit(pcb_t * proceso) {
    cambiar_estado_con_lock(proceso, EXIT);
    planificador_largo_plazo.manejar_proceso_finalizado(proceso);
}

void * ejecutar_io(void * _instancia) {
    instancia_io_t * instancia = (instancia_io_t *)_instancia;
    // TODO TOMI: Revisar esto plz
    //  Se movio el lock adentro del hilo y se agrego un semaforo para sincronizar los hilos
    mutex_lock_or_error(&(instancia->modulo->lock_queue_procesos));
    sem_post_or_error(&instancia->sem_inicio_ejecucion);
    proceso_en_espera_t * proceso_en_espera = queue_peek(instancia->modulo->procesos_en_espera);
    pcb_t * proceso = proceso_en_espera->proceso;

    t_buffer * buffer = buffer_create(sizeof(proceso_en_espera->proceso->pid) + sizeof(proceso_en_espera->tiempo));

    buffer_add_uint32(buffer, proceso_en_espera->proceso->pid);
    buffer_add_uint32(buffer, proceso_en_espera->tiempo);

    t_paquete * paquete = crear_paquete(SOLICITUD_IO, buffer);

    ssize_t bytes_enviados = enviar_paquete(instancia->socket, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        sem_post_or_error(&(instancia->modulo->sem_procesos_esperando)); // Devuelvo el semaforo a como estaba ya que el proceso seguirá esperando.
        mutex_unlock_or_error(&(instancia->modulo->lock_queue_procesos));
        // Termino el hilo de timer de suspension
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
        eliminar_instancia_io(instancia);
        return NULL;
    } else {
        free(queue_pop(instancia->modulo->procesos_en_espera));
        mutex_unlock_or_error(&(instancia->modulo->lock_queue_procesos));
    }
    t_paquete * paquete_respuesta_io = recibir_paquete(instancia->socket);

    // En caso de que se produzca una desconexión con la instancia enviamos el proceso a exit y eliminamos la instancia
    // TODO: Consultar si este comportamiento es correcto/esperable
    if (paquete_respuesta_io == NULL) {
        log_error(
            logger,
            "[KERNEL-IO]: Se ha producido una desconexion con la instancia de IO [%s] que se encontraba procesando la operacion del proceso [%d]. Se eliminara la instancia de IO y enviara el proceso a EXIT.",
            instancia->modulo->nombre,
            proceso->pid);

        // Termino el hilo de timer de suspension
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
        _enviar_proceso_a_exit(proceso);

        eliminar_instancia_io(instancia);
        return NULL;
    }

    if (paquete_respuesta_io->codigo_operacion != RESPUESTA_IO) {
        log_error(
            logger,
            "[KERNEL-IO]: Se ha recibido un código de operación inválido [%d] en el socket para recibir la respuesta de IO. Se eliminara la instancia de IO [%s] y se enviara el proceso [%d] a EXIT",
            (int)paquete_respuesta_io->codigo_operacion,
            instancia->modulo->nombre,
            proceso->pid);
        destruir_paquete(paquete_respuesta_io);

        // Termino el hilo de timer de suspension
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
        _enviar_proceso_a_exit(proceso);
        eliminar_instancia_io(instancia);
        return NULL;
    }

    uint32_t pid = buffer_read_uint32(paquete_respuesta_io->buffer);
    uint8_t operacion_exitosa = buffer_read_uint8(paquete_respuesta_io->buffer);
    destruir_paquete(paquete_respuesta_io);

    if (proceso->pid != pid) {
        log_error_and_abort(
            logger,
            "[KERNEL-IO]: El PID del proceso [%d] no coincide con el recibido en la respuesta del modulo de IO [%d]. Asumimos error en la conexion. Se eliminara la instancia de IO [%s] y se enviara el proceso [%d] a EXIT",
            proceso->pid,
            pid,
            instancia->modulo->nombre,
            proceso->pid);
    }

    if (!operacion_exitosa) {
        log_error(
            logger,
            "[KERNEL-IO]: La operación de IO no fue exitosa. Módulo %s, PID: %u",
            instancia->modulo->nombre,
            proceso->pid);
        // Termino el hilo de timer de suspension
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
        _enviar_proceso_a_exit(proceso);
        eliminar_instancia_io(instancia);
        return NULL;
    }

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
            log_error_and_abort(logger, "[KERNEL-IO] Error joineando el hilo de suspension. Error: %s", strerror(errno));
        }

        proceso->cancelar_suspension = false;

        log_info(logger, "## (%u) finalizó IO y pasa a READY", proceso->pid);
        planificador_corto_plazo.manejar_proceso_listo(proceso);
    } else if (proceso->estado == SUSP_BLOCKED) {
        // Si está en SUSP_BLOCKED debe pasar a SUSP_READY
        cambiar_estado(proceso, SUSP_READY);
        mutex_unlock_or_error(&(proceso->lock_estado));

        // Joineo el hilo que lo suspendio
        if (pthread_join(proceso->hilo_suspension, NULL) != 0) {
            log_error_and_abort(logger, "[KERNEL-IO] Error joineando el hilo de suspension. Error: %s", strerror(errno));
        }

        log_info(logger, "## (%u) finalizó IO y pasa a SUSP_READY", proceso->pid); // En los logs mínimos decía que debía decir "y pasa a READY", pero entendemos que no sería correcto
        (planificador_mediano_plazo.manejar_proceso_suspendido_listo)(proceso);
    }

    _liberar_instancia(instancia);
    return NULL;
}

instancia_io_t * obtener_primer_instancia_io_disponible(io_t * modulo) {
    bool _esta_disponible(void * ptr) {
        instancia_io_t * instancia = (instancia_io_t *)ptr;
        return instancia->estado == LIBRE;
    }

    return list_find(modulo->instancias, _esta_disponible);
}

void ejecutar_io_si_es_posible(void * _modulo) {
    io_t * modulo = (io_t *)_modulo;

    while (!modulo->debe_finalizar) {
        sem_wait_or_error(&(modulo->sem_procesos_esperando));

        if (modulo->debe_finalizar) {
            break;
        }

        sem_wait_or_error(&(modulo->sem_instancias_disponibles));

        if (modulo->debe_finalizar) {
            break;
        }
        mutex_lock_or_error(&(modulo->lock_lista_instancias));

        instancia_io_t * instancia = obtener_primer_instancia_io_disponible(modulo);
        if (instancia != NULL) {
            instancia->estado = OCUPADO;
            mutex_unlock_or_error(&(modulo->lock_lista_instancias));

            pthread_t hilo;
            // TODO TOMI: Revisar esto plz
            pthread_create(&hilo, NULL, ejecutar_io, instancia);
            pthread_detach(hilo);
            sem_wait_or_error(&instancia->sem_inicio_ejecucion);
        } else {
            mutex_unlock_or_error(&(modulo->lock_lista_instancias));
        }
    }
}

void * manejar_conexion_inicial_io(void * _socket) {
    int socket = *((int *)_socket);
    free(_socket);
    t_paquete * paquete = recibir_paquete(socket);
    if (paquete->codigo_operacion != CONEXION_IO) {
        log_error(logger, "[KERNEL-IO]: Se ha recibido un código de operación inválido [%d] en el socket para inicializar un módulo de IO", (int)paquete->codigo_operacion);
        destruir_paquete(paquete);
        // Esto se ejecuta dentro de un hilo y es lo único que hace. Al retornar, finalizamos el hilo sin afectar al resto del programa.
        return NULL;
    }

    char * nombre_modulo = buffer_read_string(paquete->buffer, NULL);
    destruir_paquete(paquete);

    mutex_lock_or_error(&lock_modulos_io);

    io_t * modulo = dictionary_get(modulos_io, nombre_modulo);
    if (modulo == NULL) {
        modulo = malloc(sizeof(io_t));
        modulo->nombre = string_duplicate(nombre_modulo);
        modulo->instancias = list_create();
        modulo->procesos_en_espera = queue_create();
        modulo->debe_finalizar = false;
        if (pthread_mutex_init(&(modulo->lock_lista_instancias), NULL) != 0) {
            // El no poder inicializar un mutex representa un error más allá de nuestro control. Decidimos abortar toda la ejecución.
            log_error_and_abort(logger, "[KERNEL-IO]: Se ha producido un error al inicializar el mutex_lock perteneciente a la lista de instancias del modulo de IO %s. Error: %s", nombre_modulo, strerror(errno));
        }
        if (pthread_mutex_init(&(modulo->lock_queue_procesos), NULL) != 0) {
            // El no poder inicializar un mutex representa un error más allá de nuestro control. Decidimos abortar toda la ejecución.
            log_error_and_abort(logger, "[KERNEL-IO]: Se ha producido un error al inicializar el mutex_lock perteneciente a la cola de procesos del modulo de IO %s. Error: %s", nombre_modulo, strerror(errno));
        }
        if (sem_init(&(modulo->sem_instancias_disponibles), 0, 0) != 0) {
            // El no poder inicializar un semáforo representa un error más allá de nuestro control. Decidimos abortar toda la ejecución.
            log_error_and_abort(logger, "[KERNEL-IO]: Se ha producido un error al inicializar el semaforo de instancias perteneciente al modulo de IO %s. Error: %s", nombre_modulo, strerror(errno));
        }
        if (sem_init(&(modulo->sem_procesos_esperando), 0, 0) != 0) {
            // El no poder inicializar un semáforo representa un error más allá de nuestro control. Decidimos abortar toda la ejecución.
            log_error_and_abort(logger, "[KERNEL-IO]: Se ha producido un error al inicializar el semaforo de procesos perteneciente al modulo de IO %s. Error: %s", nombre_modulo, strerror(errno));
        }
        dictionary_put(modulos_io, nombre_modulo, modulo);

        pthread_create(&(modulo->hilo_evaluador), NULL, (void *)ejecutar_io_si_es_posible, modulo);
    }

    instancia_io_t * instancia = malloc(sizeof(instancia_io_t));
    instancia->modulo = modulo;
    instancia->estado = LIBRE;
    instancia->socket = socket;
    sem_init_or_error(&(instancia->sem_inicio_ejecucion), 0, 0);

    mutex_lock_or_error(&(modulo->lock_lista_instancias));
    list_add(modulo->instancias, instancia);
    mutex_unlock_or_error(&(modulo->lock_lista_instancias));
    mutex_unlock_or_error(&lock_modulos_io);

    if (sem_post(&(modulo->sem_instancias_disponibles)) != 0) {
        // El no poder hacer un post a un semáforo representa un error más allá de nuestro control. Decidimos abortar toda la ejecución.
        log_error_and_abort(logger, "[KERNEL-IO]: Se ha producido un error al registrar la instancia del modulo de IO %s como disponible en el semaforo. Error: %s", nombre_modulo, strerror(errno));
    }

    log_trace(logger, "Dispositivo IO conectado: %s", nombre_modulo);
    free(nombre_modulo);
    return NULL;
}

void usar_io(pcb_t * pcb, char * nombre_io, uint32_t tiempo) {
    mutex_lock_or_error(&lock_modulos_io);
    io_t * modulo = dictionary_get(modulos_io, nombre_io);
    mutex_unlock_or_error(&lock_modulos_io);
    if (modulo == NULL) {
        cambiar_estado_con_lock(pcb, EXIT);
        planificador_largo_plazo.manejar_proceso_finalizado(pcb);
        return;
    }

    cambiar_estado_con_lock(pcb, BLOCKED);
    log_info(logger, "## (%u) - Bloqueado por IO: %s", pcb->pid, nombre_io);
    planificador_mediano_plazo.manejar_proceso_bloqueado(pcb);

    proceso_en_espera_t * proceso_en_espera = malloc(sizeof(proceso_en_espera_t));
    if (proceso_en_espera == NULL) {
        log_error_and_abort(logger, "[KERNEL-IO]: No hay memoria suficiente para instanciar proceso_en_espera_t. Este error exede el control de nuestro programa por lo que decidimos abortar la ejecución");
    }

    proceso_en_espera->proceso = pcb;
    proceso_en_espera->tiempo = tiempo;

    mutex_lock_or_error(&(modulo->lock_queue_procesos));
    queue_push(modulo->procesos_en_espera, proceso_en_espera);
    mutex_unlock_or_error(&(modulo->lock_queue_procesos));

    sem_post_or_error(&(modulo->sem_procesos_esperando));
}

void eliminar_instancia_io(instancia_io_t * instancia) {
    if (instancia == NULL) {
        // Se asume que ya se elimino la instancia
        return;
    }
    // Guardo una referencia al modulo correspondiente en caso de que sea la única instancia
    io_t * modulo = instancia->modulo;

    mutex_lock_or_error(&lock_modulos_io);
    mutex_lock_or_error(&(modulo->lock_lista_instancias));

    // Libero el socket asociado a la instancia que estoy eliminando
    // close(instancia->socket); // TODO: Revisar si es la forma correcta de liberar un socket
    if (list_remove_element(modulo->instancias, instancia)) {
        sem_destroy(&(instancia->sem_inicio_ejecucion));
        free(instancia);
        char * nombre_modulo = string_duplicate(modulo->nombre);
        // Si la lista está vacía debo eliminar todo registro del módulo
        if (list_is_empty(modulo->instancias)) {
            // Empiezo eliminandolo del diccionario de módulos para poder desbloquearlo cuanto antes
            dictionary_remove(modulos_io, modulo->nombre);
            mutex_unlock_or_error(&lock_modulos_io);

            // Elimino la lista de instancias que se encuentra vacía y ya no será necesaria
            list_destroy(modulo->instancias);

            // Se desbloquea antes de joinear ya que el hilo evaluador usa el mismo mutex y podria ocasionar un deadlock
            // Como ya se elimino del diccionario no deberia haber problema
            mutex_unlock_or_error(&(modulo->lock_lista_instancias));

            // Elimino el hilo que evalua la posibilidad de ejecutar nuevos procesos en este modulo de IO en paticular
            modulo->debe_finalizar = true;
            // sem_post_or_error(&(modulo->sem_procesos_esperando));
            pthread_cancel(modulo->hilo_evaluador);

            if (pthread_join(modulo->hilo_evaluador, NULL) != 0) {
                log_error_and_abort(logger, "[KERNEL-IO] Error joineando el hilo evaluador. Error: %s", strerror(errno));
            }

            mutex_lock_or_error(&(modulo->lock_lista_instancias));

            proceso_en_espera_t * proceso_pendiente;

            while (!queue_is_empty(modulo->procesos_en_espera) && ((proceso_pendiente = queue_pop(modulo->procesos_en_espera)) != NULL)) {
                log_trace(logger, "[KERNEL-IO] Se envio el proceso [%d] a EXIT debido a desconexion de IO [%s]", proceso_pendiente->proceso->pid, modulo->nombre);
                // Envío a EXIT los procesos que estaban esperando al módulo ya que nadie podrá resolver su requerimiento.

                log_debug(logger, "[KERNEL-IO] Cancelando hilo de suspension de PID %u", proceso_pendiente->proceso->pid);

                // Termino el hilo de timer de suspension
                sem_wait_or_error(&(proceso_pendiente->proceso->sem_hilo_suspension_iniciado));
                sem_wait_or_error(&(proceso_pendiente->proceso->sem_hilo_suspension_seteado));
                mutex_lock_or_error(&(proceso_pendiente->proceso->lock_condicion_bloqueado));
                proceso_pendiente->proceso->cancelar_suspension = true;
                pthread_cond_signal(&(proceso_pendiente->proceso->cond_bloqueado));
                mutex_unlock_or_error(&(proceso_pendiente->proceso->lock_condicion_bloqueado));
                log_debug(logger, "[KERNEL-IO] Joineando hilo de suspension de PID %u", proceso_pendiente->proceso->pid);
                if (pthread_join(proceso_pendiente->proceso->hilo_suspension, NULL) != 0) {
                    log_error_and_abort(logger, "[KERNEL-PROCESOS] Error joineando el hilo de suspension. Error: %s", strerror(errno));
                }
                proceso_pendiente->proceso->cancelar_suspension = false;
                cambiar_estado_con_lock(proceso_pendiente->proceso, EXIT);
                planificador_largo_plazo.manejar_proceso_finalizado(proceso_pendiente->proceso);

                free(proceso_pendiente);
            }

            queue_destroy(modulo->procesos_en_espera);

            if (pthread_mutex_destroy(&(modulo->lock_queue_procesos)) != 0) {
                log_error_and_abort(logger, "[IO] Se ha producido un error al destruir el mutex de la queue de procesos. Error: %s", strerror(errno));
            }

            mutex_unlock_or_error(&(modulo->lock_lista_instancias));
            if (pthread_mutex_destroy(&(modulo->lock_lista_instancias)) != 0) {
                log_error_and_abort(logger, "[IO] Se ha producido un error al destruir el mutex de la lista de instancias. Error: %s", strerror(errno));
            }

            if (sem_destroy(&(modulo->sem_instancias_disponibles)) != 0) {
                log_error_and_abort(logger, "[IO] Se ha producido un error al destruir el semaforo de instancias disponibles. Error: %s", strerror(errno));
            }

            if (sem_destroy(&(modulo->sem_procesos_esperando)) != 0) {
                log_error_and_abort(logger, "[IO] Se ha producido un error al destruir el semaforo de procesos esperando. Error: %s", strerror(errno));
            }

            // Libero el espacio en memoria utilizado para guardar el nombre del módulo que acabo de eliminar
            free(modulo->nombre);
            // Libero el espacio en memoria utilizado para guardar el struct del módulo que acabo de eliminar
            free(modulo);
            log_trace(logger, "[KERNEL-IO] La instancia del modulo de IO [%s] se elimino. Como era la única restante, se eliminó toda referencia al modulo.", nombre_modulo);
        } else {
            int cantidad_instancias_restantes = list_size(modulo->instancias);
            mutex_unlock_or_error(&(modulo->lock_lista_instancias));
            mutex_unlock_or_error(&lock_modulos_io);
            log_trace(logger, "[KERNEL-IO] Se elimino una instnacia del modulo de io [%s]. Aun quedan %d instancias.", nombre_modulo, cantidad_instancias_restantes);
        }
        free(nombre_modulo);
    } else {
        log_error(logger, "[KERNEL-IO] La instancia del modulo de IO [%s] que se desea eliminar no fue encontrada", instancia->modulo->nombre);
        mutex_unlock_or_error(&(modulo->lock_lista_instancias));
        mutex_unlock_or_error(&lock_modulos_io);
    }
}

void finalizar_sistema_io() {
    dictionary_destroy_and_destroy_elements(modulos_io, enviar_fin_sistema_io_modulos);
}

void enviar_fin_sistema_io_modulos(void * io_void) {
    io_t * io = (io_t *)io_void;
    list_destroy_and_destroy_elements(io->instancias, enviar_fin_sistema_io_instancias);
}

void enviar_fin_sistema_io_instancias(void * instancia_io_void) {
    instancia_io_t * instancia_io = (instancia_io_t *)instancia_io_void;
    if (enviar_handshake(instancia_io->socket, SHUTDOWN_IO) == 0) {
        log_error(logger, "[KERNEL] No se pudo enviar la señal de SHUTDOWN a io con FD socket %d", instancia_io->socket);
    }
    close(instancia_io->socket);
}