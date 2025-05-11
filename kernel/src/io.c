#include <io.h>

t_dictionary * modulos_io;

// TODO: Cambiar de nombre
void init() {
    modulos_io = dictionary_create();
}

void * manejar_conexion_inicial_io(void * _socket) {
    int socket = *((int *)_socket);
    t_paquete * paquete = recibir_paquete(socket);
    // TODO: Agregar mutex_lock sobre el diccionario modulos_io
    if (paquete->codigo_operacion != CONEXION_IO) {
        destruir_paquete(paquete);
        // TODO Probablemente haya que matar solo al hilo. Revisar
        log_error_and_abort(logger, "Se ha recibido un código de operación inválido en el socket para inicializar un módulo de IO");
    }

    char * nombre_modulo = buffer_read_string(paquete->buffer, NULL);
    destruir_paquete(paquete);

    io_t * modulo = dictionary_get(modulos_io, nombre_modulo);
    if (modulo == NULL) {
        modulo = malloc(sizeof(io_t));
        modulo->instancias = list_create();
        modulo->procesos_en_espera = queue_create();
        if (pthread_mutex_init(&(modulo->lock_lista_instancias), NULL) == -1) {
            // TODO Probablemente haya que matar solo al hilo. Revisar
            log_error_and_abort(logger, "Se producido un error al inicializar el mutex_lock perteneciente a la lista de instancias del modulo de IO %s. Error: %s", nombre_modulo, strerror(errno));
        }
        if (pthread_mutex_init(&(modulo->lock_queue_procesos), NULL) == -1) {
            // TODO Probablemente haya que matar solo al hilo. Revisar
            log_error_and_abort(logger, "Se producido un error al inicializar el mutex_lock perteneciente a la cola de procesos del modulo de IO %s. Error: %s", nombre_modulo, strerror(errno));
        }
        if (sem_init(&(modulo->sem_instancias_disponibles), 0, 0) == -1) {
            // TODO Probablemente haya que matar solo al hilo. Revisar
            log_error_and_abort(logger, "Se producido un error al inicializar el semaforo de instancias perteneciente al modulo de IO %s. Error: %s", nombre_modulo, strerror(errno));
        }
        if (sem_init(&(modulo->sem_procesos_esperando), 0, 0) == -1) {
            // TODO Probablemente haya que matar solo al hilo. Revisar
            log_error_and_abort(logger, "Se producido un error al inicializar el semaforo de procesos perteneciente al modulo de IO %s. Error: %s", nombre_modulo, strerror(errno));
        }
        dictionary_put(modulos_io, nombre_modulo, modulo);

        pthread_create(&(modulo->hilo_evaluador), NULL, ejecutar_io_si_es_posible, modulo);
    }

    instancia_io_t * instancia = malloc(sizeof(instancia_io_t));
    instancia->modulo = modulo;
    instancia->estado = LIBRE;
    instancia->socket = socket;
    list_add(modulo->instancias, instancia);
    if (sem_post(&(modulo->sem_instancias_disponibles)) == -1) {
        // TODO Probablemente haya que matar solo al hilo. Revisar
        log_error_and_abort(logger, "Se producido un error al registrar la instancia del modulo de IO %s como disponible en el semaforo. Error: %s", nombre_modulo, strerror(errno));
    }

    log_info(logger, "Dispositivo IO conectado: %s", nombre_modulo);
    free(nombre_modulo);
}

void usar_io(pcb_t * pcb, char * nombre_io, uint32_t tiempo) {
    io_t * modulo = dictionary_get(modulos_io, nombre_io);
    if (modulo == NULL) {
        pcb->estado = EXIT;
        return;
    }
    pcb->estado = BLOCKED; // TODO: Revisar que pasa con el susp_blocked;
    proceso_en_espera_t * proceso_en_espera = malloc(sizeof(proceso_en_espera_t));
    if (proceso_en_espera == NULL) {
        // TODO: Mejorar el nombre
        log_error_and_abort(logger, "No hay memoria suficiente para crear el elemento de la lista pendiente de io");
    }

    proceso_en_espera->proceso = pcb;
    proceso_en_espera->tiempo = tiempo;

    pthread_mutex_lock(&(modulo->lock_queue_procesos));
    queue_push(modulo->procesos_en_espera, proceso_en_espera);
    pthread_mutex_unlock(&(modulo->lock_queue_procesos));

    sem_post(&(modulo->sem_procesos_esperando)); // TODO: Evaluar error devuelto
}

io_t * obtener_modulo_io(char * nombre_modulo) {
    return dictionary_get(modulos_io, nombre_modulo);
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
    while (1) {
        sem_wait(&modulo->sem_procesos_esperando);
        sem_wait(&modulo->sem_instancias_disponibles);

        pthread_mutex_lock(&(modulo->lock_lista_instancias));

        instancia_io_t * instancia = obtener_primer_instancia_io_disponible(modulo);
        instancia->estado = OCUPADO;
        pthread_mutex_unlock(&(modulo->lock_lista_instancias));

        pthread_t * hilo;
        pthread_create(&hilo, NULL, ejecutar_io, instancia);
    }
}

void * ejecutar_io(void * _instancia) {
    instancia_io_t * instancia = (instancia_io_t *)_instancia;
    pthread_mutex_lock(&(instancia->modulo->lock_queue_procesos));

    proceso_en_espera_t * proceso_en_espera = queue_peek(instancia->modulo->procesos_en_espera);
    pcb_t * proceso = proceso_en_espera->proceso;

    t_buffer * buffer = buffer_create(sizeof(proceso_en_espera->proceso->pid) + sizeof(proceso_en_espera->tiempo));

    buffer_add_uint32(buffer, proceso_en_espera->proceso->pid);
    buffer_add_uint32(buffer, proceso_en_espera->tiempo);

    t_paquete * paquete = crear_paquete(SOLICITUD_IO, buffer);

    ssize_t bytes_enviados = enviar_paquete(instancia->socket, paquete, NULL);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        sem_post(instancia->modulo->procesos_en_espera); // Devuelvo el semaforo a como estaba ya que el proceso seguirá esperando.
        eliminar_instancia_io(instancia);
    } else {
        free(queue_pop(instancia->modulo->procesos_en_espera));
    }
    pthread_mutex_unlock(&(instancia->modulo->lock_queue_procesos));
    t_paquete * paquete_respuesta_io = recibir_paquete(socket);

    // En caso de que se produzca una desconexión con la instancia enviamos el proceso a exit y eliminamos la instancia
    // TODO: Consultar si este comportamiento es correcto/esperable
    if (paquete_respuesta_io == NULL) {
        proceso->estado = EXIT;
        eliminar_instancia_io(instancia);
        return;
    }

    if (paquete_respuesta_io->codigo_operacion != RESPUESTA_IO) {
        destruir_paquete(paquete_respuesta_io);
        // TODO Probablemente haya que matar solo al hilo. Revisar
        log_error_and_abort(logger, "Se ha recibido un código de operación inválido en el socket para recibir la respuesta de IO");
    }

    uint32_t * pid = buffer_read_uint32(paquete_respuesta_io->buffer);
    destruir_paquete(paquete_respuesta_io);
    if (proceso->pid != pid) {
        // TODO: Revisar qué hacer en caso de que no coincidan
        log_error_and_abort(logger, "El PID del proceso no coincide con el recibido del IO");
    }

    sem_post(&(instancia->modulo->sem_instancias_disponibles)); // TODO: Evaluar error devuelto
}

void eliminar_instancia_io(instancia_io_t * instancia) {
    // TODO: Manejar error de conexión con el módulo de IO. Eliminar instancia. Si era la única instancia, eliminar módulo del diccionario de módulos y mandar todos los procesos bloqueados a EXIT. Generar logs acordes
    // Tener cuidado con el mutex_lock!!
}