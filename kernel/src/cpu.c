#include <cpu.h>
t_dictionary * cpus_pendientes;
pthread_mutex_t lock_cpus_pendientes;
t_list * cpus;
pthread_mutex_t lock_cpus;

bool estaCompleto(cpu_t * cpu) {
    return cpu->socket_dispatch > -1 && cpu->socket_interrupt > -1;
}

void init_cpu() {
    cpus_pendientes = dictionary_create();
    cpus = list_create();
    if (pthread_mutex_init(&lock_cpus_pendientes, NULL) != 0) {
        log_error_and_abort(logger, "[KERNEL-CPU] Se ha producido un error al inicializar el mutex_lock para el diccionario de cpus_pendientes. Error: %s", strerror(errno));
    }

    if (pthread_mutex_init(&lock_cpus, NULL) != 0) {
        log_error_and_abort(logger, "[KERNEL-CPU] Se ha producido un error al inicializar el mutex_lock para la lista de cpus. Error: %s", strerror(errno));
    }
}

void manejar_conexion_inicial_cpu(int socket, bool esDispatch) {
    t_paquete * paquete = recibir_paquete(socket);
    if (paquete->codigo_operacion != (esDispatch ? CONEXION_CPU_DISPATCH : CONEXION_CPU_INTERRUPT)) {
        // No abortamos porque se encuentra dentro de un hilo que sólo hace esto. Al retornar el hilo finaliza.
        log_error(
            logger,
            "[KERNEL-CPU] Se ha recibido un código de operación inválido [%d] en el socket para entablar la conexión desde CPU %s",
            (int)paquete->codigo_operacion,
            esDispatch ? "DISPATCH" : "INTERRUPT");
        destruir_paquete(paquete);
        return;
    }

    char * identificador_cpu = buffer_read_string(paquete->buffer, NULL);
    destruir_paquete(paquete);

    mutex_lock_or_error(&lock_cpus_pendientes);
    cpu_t * cpu = dictionary_get(cpus_pendientes, identificador_cpu);
    if (cpu == NULL) {
        // CPU no fue creada
        cpu = malloc(sizeof(cpu_t));
        cpu->socket_dispatch = -1;
        cpu->socket_interrupt = -1;
        cpu->identificador = string_duplicate(identificador_cpu);
        cpu->estado = CPU_LIBRE;
        if (pthread_mutex_init(&(cpu->lock_estado), NULL) != 0) {
            // Abortamos dado que el no poder iniciar un mutex implica un error más allá de nuestro control
            log_error_and_abort(logger, "[KERNEL-CPU] Se ha producido un error al inicializar el mutex_lock para la CPU nueva. Error: %s", strerror(errno));
        }
        dictionary_put(cpus_pendientes, identificador_cpu, cpu);
    }

    mutex_unlock_or_error(&lock_cpus_pendientes);

    int * socket_destino;

    if (esDispatch) {
        socket_destino = &(cpu->socket_dispatch);
    } else {
        socket_destino = &(cpu->socket_interrupt);
    }

    if (*socket_destino != -1) {
        close(*socket_destino);
        log_warning(logger, "[KERNEL-CPU] El puerto %s de la CPU [%s] ha sido reemplazo debido a una nueva conexión", esDispatch ? "DISPATCH" : "INTERRUPT", identificador_cpu);
    }

    *socket_destino = socket;

    // Enviamos respuesta a la CPU para completar el handshake
    t_buffer * buffer_respuesta = buffer_create(buffer_calculate_string_size_on_buffer(cpu->identificador));
    buffer_add_string(buffer_respuesta, cpu->identificador);
    t_paquete * paquete_respuesta_handshake = crear_paquete((esDispatch ? RESPUESTA_CONEXION_CPU_DISPATCH : RESPUESTA_CONEXION_CPU_INTERRUPT), buffer_respuesta);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete_respuesta_handshake, 0);
    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[KERNEL-CPU] Se ha producido un error al enviar la respuesta al handshake de la conexión %s para la CPU [%s]", esDispatch ? "DISPATCH" : "INTERRUPT", identificador_cpu);
    }
    destruir_paquete(paquete_respuesta_handshake);

    if (estaCompleto(cpu)) {
        mutex_lock_or_error(&lock_cpus);
        list_add(cpus, cpu);
        mutex_unlock_or_error(&lock_cpus);
        log_trace(logger, "[KERNEL-CPU] Se completó la conexión con la CPU [%s]", identificador_cpu);
        ejecutar_procesos_si_es_posible();
    }

    // FIXME: Revisar qué log va acá
    log_trace(logger, "[KERNEL-CPU] Se recibió conexión de %s para la CPU [%s]", esDispatch ? "DISPATCH" : "INTERRUPT", identificador_cpu);
    free(identificador_cpu);
}

void * manejar_conexion_inicial_cpu_dispatch(void * _socket) {
    manejar_conexion_inicial_cpu(*((int *)_socket), true);
    free(_socket);
    return NULL;
}

void * manejar_conexion_inicial_cpu_interrupt(void * _socket) {
    manejar_conexion_inicial_cpu(*((int *)_socket), false);
    free(_socket);
    return NULL;
}

bool _esta_libre(void * _cpu) {
    cpu_t * cpu = (cpu_t *)_cpu;
    return cpu->estado == CPU_LIBRE;
}

bool hay_cpus_conectados() {
    return !list_is_empty(cpus);
}

bool hay_cpus_libres() {
    return list_any_satisfy(cpus, _esta_libre);
}

cpu_t * obtener_cpu_disponible() {
    if (!hay_cpus_libres()) {
        return NULL;
    }
    // Obtenemos la primer CPU libre y la devolvemos
    t_list * cpus_disponibles = list_filter(cpus, _esta_libre);
    cpu_t * primer_cpu_disponible = (cpu_t *)list_get(cpus_disponibles, 0);
    list_destroy(cpus_disponibles);
    return primer_cpu_disponible;
}

typedef struct {
    pcb_t * proceso;
    cpu_t * cpu;
} datos_ejecucion_cpu_t;

void * _ejecutar_en_cpu_y_procesar_respuesta(void * _datos) {
    datos_ejecucion_cpu_t * datos = (datos_ejecucion_cpu_t *)_datos;

    bool ejecucion_finalizada = false;
    while (!ejecucion_finalizada) {
        t_buffer * buffer = buffer_create(sizeof(datos->proceso->pid) + sizeof(datos->proceso->pc));
        buffer_add_uint32(buffer, datos->proceso->pid);
        buffer_add_uint32(buffer, datos->proceso->pc);

        t_paquete * paquete = crear_paquete(SOLICITUD_EJECUCION_CPU, buffer);

        ssize_t bytes_enviados = enviar_paquete(datos->cpu->socket_dispatch, paquete, 0);
        destruir_paquete(paquete);

        if (bytes_enviados <= 0) {
            log_error(logger, "[KERNEL-CPU] Se ha producido un error al solicitar la ejecucion del proceso [%d] en la CPU [%s]", datos->proceso->pid, datos->cpu->identificador);
            // TODO: Ver qué hacer en caso de que el mensaje se haya enviado mal
            free(datos);
            return NULL;
        }
        log_trace(logger, "[KERNEL-CPU] Se ha solicitado la ejecucion del proceso [%d] a partir del PC [%d] en la CPU [%s]", datos->proceso->pid, datos->proceso->pc, datos->cpu->identificador);

        t_paquete * paquete_respuesta_cpu = recibir_paquete(datos->cpu->socket_dispatch);

        if (paquete_respuesta_cpu->codigo_operacion == CPU_INTERRUPCION || paquete_respuesta_cpu->codigo_operacion == CPU_FINALIZO_PROC || paquete_respuesta_cpu->codigo_operacion == CPU_SYSCALL_IO || paquete_respuesta_cpu->codigo_operacion == CPU_SYSCALL_INIT_PROC || paquete_respuesta_cpu->codigo_operacion == CPU_SYSCALL_DM) {

            uint32_t pid_recibido = buffer_read_uint32(paquete_respuesta_cpu->buffer);
            if (datos->proceso->pid != pid_recibido) {
                log_error_and_abort(logger, "[KERNEL-CPU] El PID del proceso no coincide con el enviado");
            }
            datos->proceso->pc = buffer_read_uint32(paquete_respuesta_cpu->buffer);

            switch (paquete_respuesta_cpu->codigo_operacion) {
            case CPU_INTERRUPCION: {
                // Liberamos a la CPU

                mutex_lock_or_error(&lock_cpus);
                mutex_lock_or_error(&(datos->cpu->lock_estado));
                datos->cpu->estado = CPU_LIBRE;
                mutex_unlock_or_error(&(datos->cpu->lock_estado));
                mutex_unlock_or_error(&lock_cpus);

                cambiar_estado_con_lock(datos->proceso, READY);
                planificador_corto_plazo.manejar_proceso_listo(datos->proceso);

                ejecucion_finalizada = true;
                break;
            }
            case CPU_FINALIZO_PROC: {
                log_info(logger, "## (%u) - Solicitó syscall: EXIT", datos->proceso->pid);
                // Liberamos a la CPU
                mutex_lock_or_error(&lock_cpus);
                mutex_lock_or_error(&(datos->cpu->lock_estado));
                datos->cpu->estado = CPU_LIBRE;
                mutex_unlock_or_error(&(datos->cpu->lock_estado));
                mutex_unlock_or_error(&lock_cpus);

                cambiar_estado_con_lock(datos->proceso, EXIT);
                planificador_largo_plazo.manejar_proceso_finalizado(datos->proceso);
                ejecucion_finalizada = true;
                break;
            }
            case CPU_SYSCALL_IO: {
                log_info(logger, "## (%u) - Solicitó syscall: IO", datos->proceso->pid);
                char * nombre_dispositivo = buffer_read_string(paquete_respuesta_cpu->buffer, NULL);
                uint32_t tiempo_io = buffer_read_uint32(paquete_respuesta_cpu->buffer);

                // Liberamos a la CPU
                mutex_lock_or_error(&lock_cpus);
                mutex_lock_or_error(&(datos->cpu->lock_estado));
                datos->cpu->estado = CPU_LIBRE;
                mutex_unlock_or_error(&(datos->cpu->lock_estado));
                mutex_unlock_or_error(&lock_cpus);

                usar_io(datos->proceso, nombre_dispositivo, tiempo_io);
                free(nombre_dispositivo);

                ejecucion_finalizada = true;
                break;
            }
            case CPU_SYSCALL_INIT_PROC: {
                log_info(logger, "## (%u) - Solicitó syscall: INIT_PROC", datos->proceso->pid);
                char * archivo_instrucciones = buffer_read_string(paquete_respuesta_cpu->buffer, NULL);
                uint32_t tamanio = buffer_read_uint32(paquete_respuesta_cpu->buffer);
                crear_proceso_nuevo(archivo_instrucciones, tamanio);
                break;
            }
            case CPU_SYSCALL_DM: {
                log_info(logger, "## (%u) - Solicitó syscall: DUMP_MEMORY", datos->proceso->pid);
                cambiar_estado_con_lock(datos->proceso, BLOCKED);
                log_trace(logger, "## (%u) - Bloqueado por DUMP_MEMORY", datos->proceso->pid);

                // Liberamos a la CPU
                mutex_lock_or_error(&lock_cpus);
                mutex_lock_or_error(&(datos->cpu->lock_estado));
                datos->cpu->estado = CPU_LIBRE;
                mutex_unlock_or_error(&(datos->cpu->lock_estado));
                mutex_unlock_or_error(&lock_cpus);

                ejecucion_finalizada = true;

                planificador_mediano_plazo.manejar_proceso_bloqueado(datos->proceso);
                int socket_memoria = inicializar_conexion_memoria();

                t_buffer * buffer = buffer_create(sizeof(datos->proceso->pid));
                buffer_add_uint32(buffer, datos->proceso->pid);

                t_paquete * paquete = crear_paquete(SOLICITUD_MEMORY_DUMP, buffer);

                ssize_t bytes_enviados = enviar_paquete(socket_memoria, paquete, 0);
                destruir_paquete(paquete);

                if (bytes_enviados <= 0) {
                    log_error(logger, "[KERNEL-MEMORIA] Error al solicitar el memory dump del proceso [%d]", datos->proceso->pid);
                    cambiar_estado_con_lock(datos->proceso, EXIT);
                    planificador_largo_plazo.manejar_proceso_finalizado(datos->proceso);
                    return false;
                }

                t_paquete * paquete_recibido = recibir_paquete(socket_memoria);

                cerrar_conexion(socket_memoria);

                if (paquete_recibido->codigo_operacion != RESPUESTA_MEMORY_DUMP) {
                    log_error(
                        logger,
                        "[KERNEL-MEMORIA] Se ha recibido un código de operación inválido [%d] en la respuesta de la solicitud para el memory dump del proceso [%d]",
                        (int)paquete_recibido->codigo_operacion,
                        datos->proceso->pid);
                    destruir_paquete(paquete_recibido);
                    cambiar_estado_con_lock(datos->proceso, EXIT);
                    planificador_largo_plazo.manejar_proceso_finalizado(datos->proceso);
                    return false;
                }

                uint32_t pid_recibido_memoria = buffer_read_uint32(paquete_recibido->buffer);
                if (datos->proceso->pid != pid_recibido_memoria) {
                    log_error(
                        logger,
                        "[KERNEL-MEMORIA] El PID del proceso [%d] no coincide con el recibido de la memoria [%d]",
                        datos->proceso->pid,
                        pid_recibido_memoria);
                    cambiar_estado_con_lock(datos->proceso, EXIT);
                    planificador_largo_plazo.manejar_proceso_finalizado(datos->proceso);
                    // TODO: Revisar si deberiamos abortar ya que parece ser un error grave
                    return false;
                }

                // TODO: Chequear qué hacemos con esto
                bool operacion_exitosa = buffer_read_uint8(paquete_recibido->buffer);
                destruir_paquete(paquete_recibido);

                if (!operacion_exitosa) {
                    cambiar_estado_con_lock(datos->proceso, EXIT);
                    planificador_largo_plazo.manejar_proceso_finalizado(datos->proceso);
                } else {
                    mutex_lock_or_error(&(datos->proceso->lock_estado));
                    if (datos->proceso->estado == BLOCKED) {
                        cambiar_estado(datos->proceso, READY);
                        mutex_unlock_or_error(&(datos->proceso->lock_estado));
                        planificador_corto_plazo.manejar_proceso_listo(datos->proceso);
                    } else if (datos->proceso->estado == SUSP_BLOCKED) {
                        // Si está en SUSP_BLOCKED debe pasar a SUSP_READY
                        cambiar_estado(datos->proceso, SUSP_READY);
                        mutex_unlock_or_error(&(datos->proceso->lock_estado));
                        (planificador_mediano_plazo.manejar_proceso_suspendido_listo)(datos->proceso);
                    }
                }
            }
            }
        } else {
            log_error_and_abort(logger, "[KERNEL-CPU] Se ha recibido un código de operación inválido en el socket para recibir la respuesta del CPU");
        }
        destruir_paquete(paquete_respuesta_cpu);
    }

    free(datos);
    return NULL;
}

void ejecutar_proceso_en_cpu(pcb_t * proceso, cpu_t * cpu) {
    datos_ejecucion_cpu_t * datos = malloc(sizeof(datos_ejecucion_cpu_t));
    datos->proceso = proceso;
    datos->cpu = cpu;

    pthread_t hilo;
    pthread_create(&hilo, NULL, _ejecutar_en_cpu_y_procesar_respuesta, datos);
    pthread_detach(hilo);
}