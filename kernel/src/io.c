#include <io.h>

t_dictionary * modulos_io;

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
    // TODO: Mejorar nombre de variable; modulos_equivalentes refiere a todas las conexiones existentes con un módulo con el mismo nombre
    io_t * modulo = dictionary_get(modulos_io, nombre_modulo);
    if (modulo == NULL) {
        modulo = malloc(sizeof(io_t));
        modulo->instancias = list_create();
        modulo->procesos_en_espera = queue_create();
        if (!pthread_mutex_init(&(modulo->semaforo_instancias), NULL)) {
            // TODO Probablemente haya que matar solo al hilo. Revisar
            log_error_and_abort(logger, "Se producido un error al inicializar el mutex_lock perteneciente al módulo de IO %s", nombre_modulo);
        }
        dictionary_put(modulos_io, nombre_modulo, modulo);
    }

    log_info(logger, "Dispositivo IO conectado: %s", nombre_modulo);
    free(nombre_modulo);

    instancia_io_t * instancia = malloc(sizeof(instancia_io_t));
    instancia->estado = LIBRE;
    instancia->socket = socket;
    list_add(modulo->instancias, instancia);
    // TODO: Revisar si hay procesos en espera para esta IO, si hay, asignarle uno
    sleep(10);
    proceso_en_espera_t * proceso_en_espera = queue_peek(modulo->procesos_en_espera);
    if (proceso_en_espera != NULL) {
        usar_io(proceso_en_espera->proceso, nombre_modulo, proceso_en_espera->tiempo);
    }
}

void usar_io(pcb_t * pcb, char * nombre_io, uint32_t tiempo) {
    io_t * modulo = dictionary_get(modulos_io, nombre_io);
    if (modulo == NULL) {
        // TODO: Enviar el proceso a exit
    }
    // TODO: Bloquear el proceso
    proceso_en_espera_t * proceso_en_espera = malloc(sizeof(proceso_en_espera_t));
    if (proceso_en_espera == NULL) {
        // TODO: Mejorar el nombre
        log_error_and_abort(logger, "No hay memoria suficiente para crear el elemento de la lista pendiente de io");
    }

    proceso_en_espera->proceso = pcb;
    proceso_en_espera->tiempo = tiempo;

    queue_push(modulo->procesos_en_espera, proceso_en_espera);
    ejecutar_io_si_es_posible(nombre_io);
}

io_t * obtener_modulo_io(char * nombre_modulo) {
    return dictionary_get(modulos_io, nombre_modulo);
}

bool hay_procesos_esperando_io(io_t * modulo) {
    return !queue_is_empty(modulo->procesos_en_espera);
}

instancia_io_t * obtener_primer_instancia_io_disponible(io_t * modulo) {
    bool _esta_disponible(void * ptr) {
        instancia_io_t * instancia = (instancia_io_t *)ptr;
        return instancia->estado == LIBRE;
    }

    return list_find(modulo->instancias, _esta_disponible);
}

bool hay_instancias_disponibles(io_t * modulo) {
    return obtener_primer_instancia_io_disponible(modulo) != NULL;
}

void ejecutar_io_si_es_posible(io_t * modulo) {
    pthread_mutex_lock(&(modulo->semaforo_instancias));
    if (!hay_procesos_esperando_io(modulo) || !hay_instancias_disponibles(modulo)) {
        // Si no es posible ejecutar ninguna operación de IO por alguno de los dos motivos, no continúo con la ejecución.
        return;
    }

    instancia_io_t * instancia = obtener_primer_instancia_io_disponible(modulo);
    instancia->estado = OCUPADO;

    proceso_en_espera_t * proceso_en_espera = queue_peek(modulo->procesos_en_espera);

    t_buffer * buffer = buffer_create(sizeof(proceso_en_espera->proceso->pid) + sizeof(proceso_en_espera->tiempo));

    buffer_add_uint32(buffer, proceso_en_espera->proceso->pid);
    buffer_add_uint32(buffer, proceso_en_espera->tiempo);

    t_paquete * paquete = crear_paquete(SOLICITUD_IO, buffer);

    ssize_t bytes_enviados = enviar_paquete(instancia->socket, paquete, NULL);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        // TODO: Manejar error de conexión con el módulo de IO. Eliminar instancia. Si era la única instancia, eliminar módulo del diccionario de módulos y mandar todos los procesos bloqueados a EXIT. Generar logs acordes
        // Tener cuidado con el mutex_lock!!
    } else {
        free(queue_pop(modulo->procesos_en_espera));
    }

    pthread_mutex_unlock(&(modulo->semaforo_instancias));
}