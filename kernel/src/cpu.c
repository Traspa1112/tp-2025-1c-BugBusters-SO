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
    if (pthread_mutex_init(&lock_cpus_pendientes, NULL) == -1) {
        log_error_and_abort(logger, "[KERNEL-CPU] Se producido un error al inicializar el mutex_lock para el diccionario de cpus_pendientes. Error: %s", strerror(errno));
    }

    if (pthread_mutex_init(&lock_cpus, NULL) == -1) {
        log_error_and_abort(logger, "[KERNEL-CPU] Se producido un error al inicializar el mutex_lock para la lista de cpus. Error: %s", strerror(errno));
    }
}

void * manejar_conexion_inicial_cpu_dispatch(void * _socket) {
    manejar_conexion_inicial_cpu(*((int *)_socket), true);
}

void * manejar_conexion_inicial_cpu_interrupt(void * _socket) {
    manejar_conexion_inicial_cpu(*((int *)_socket), false);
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

    pthread_mutex_lock(&lock_cpus_pendientes); // FIXME: Evaluar error devuelto
    cpu_t * cpu = dictionary_get(cpus_pendientes, identificador_cpu);
    if (cpu == NULL) {
        // CPU no fue creada
        cpu = malloc(sizeof(cpu_t));
        cpu->socket_dispatch = -1;
        cpu->socket_interrupt = -1;
        cpu->identificador = identificador_cpu;
        cpu->estado = CPU_LIBRE;
        if (pthread_mutex_init(&(cpu->lock_estado), NULL) == -1) {
            // Abortamos dado que el no poder iniciar un mutex implica un error más allá de nuestro control
            log_error_and_abort(logger, "[KERNEL-CPU] Se producido un error al inicializar el mutex_lock para la CPU nueva. Error: %s", strerror(errno));
        }
        dictionary_put(cpus_pendientes, identificador_cpu, cpu);
    }

    pthread_mutex_unlock(&lock_cpus_pendientes); // FIXME: Evaluar error devuelto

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

    if (estaCompleto(cpu)) {
        pthread_mutex_lock(&lock_cpus); // FIXME: Evaluar error devuelto
        list_add(cpus, cpu);
        pthread_mutex_unlock(&lock_cpus); // FIXME: Evaluar error devuelto
        log_trace(logger, "[KERNEL-CPU] Se completó la conexión con la CPU [%s]", identificador_cpu);
    }

    // FIXME: Revisar qué log va acá
    log_trace(logger, "[KERNEL-CPU] Se recibió conexión de %s para la CPU [%s]", esDispatch ? "DISPATCH" : "INTERRUPT", identificador_cpu);
    free(identificador_cpu);
}

bool _esta_libre(cpu_t * cpu) {
    return cpu->estado == CPU_LIBRE;
}

bool hay_cpus_libres() {
    return list_any_satisfy(cpus, _esta_libre);
}

cpu_t * obtener_cpu_disponible() {
    if (!hay_cpus_libres()) {
        return NULL;
    }
    // Obtenemos la primer CPU libre y la devolvemos
    return list_get(list_filter(cpus, _esta_libre), 0);
}

typedef struct {
    pcb_t * proceso;
    cpu_t * cpu;
} datos_ejecucion_cpu_t;

void * _ejecutar_en_cpu_y_procesar_respuesta(void * _datos) {
    datos_ejecucion_cpu_t * datos = (datos_ejecucion_cpu_t *)_datos;

    t_buffer * buffer = buffer_create(sizeof(datos->proceso->pid) + sizeof(datos->proceso->pc));
    buffer_add_uint32(buffer, datos->proceso->pid);
    buffer_add_uint32(buffer, datos->proceso->pc);

    t_paquete * paquete = crear_paquete(SOLICITUD_EJECUCION_CPU, buffer);

    ssize_t bytes_enviados = enviar_paquete(datos->cpu->socket_dispatch, paquete, NULL);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        log_error(logger, "[KERNEL-CPU] Se ha producido un error al solicitar la ejecucion del proceso [%d] en la CPU [%s]", datos->proceso->pid, datos->cpu->identificador);
        // TODO: Ver qué hacer en caso de que el mensaje se haya enviado mal
        free(datos);
        return;
    }
    log_trace(logger, "[KERNEL-CPU] Se ha solicitado la ejecucion del proceso [%d] a partir del PC [%d] en la CPU [%s]", datos->proceso->pid, datos->proceso->pc, datos->cpu->identificador);

    t_paquete * paquete_respuesta_cpu = recibir_paquete(datos->cpu->socket_dispatch);
    // FIXME: Implementar las otras variantes
    switch (paquete_respuesta_cpu->codigo_operacion) {
    case CPU_INTERRUPCION: {
        uint32_t pid = buffer_read_uint32(paquete_respuesta_cpu->buffer);
        if (datos->proceso->pid != pid) {
            log_error_and_abort(logger, "[KERNEL-CPU] El PID del proceso no coincide con el enviado");
        }

        uint32_t pc = buffer_read_uint32(paquete_respuesta_cpu->buffer);
        // Liberamos a la CPU
        pthread_mutex_lock(&(datos->cpu->lock_estado));
        datos->proceso->estado = CPU_LIBRE;
        pthread_mutex_unlock(&(datos->cpu->lock_estado));

        pthread_mutex_lock(&(datos->proceso->lock_estado));
        datos->proceso->estado = READY;
        pthread_mutex_unlock(&(datos->proceso->lock_estado));
        datos->proceso->pc = pc;
        planificador_corto_plazo.manejar_proceso_listo(datos->proceso);
    }
    default: {
        destruir_paquete(paquete_respuesta_cpu);
        log_error_and_abort(logger, "[KERNEL-CPU] Se ha recibido un código de operación inválido en el socket para recibir la respuesta del CPU");
        break;
    }
    }
    free(datos);
}

void ejecutar_proceso_en_cpu(pcb_t * proceso, cpu_t * cpu) {
    datos_ejecucion_cpu_t * datos = malloc(sizeof(datos_ejecucion_cpu_t));
    datos->proceso = proceso;
    datos->cpu = cpu;

    pthread_t * hilo;
    pthread_create(&hilo, NULL, _ejecutar_en_cpu_y_procesar_respuesta, datos);
}