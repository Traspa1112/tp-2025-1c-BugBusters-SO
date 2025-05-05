#include <io.h>

t_dictionary * modulos_io;

void init() {
    modulos_io = dictionary_create();
}

void manejar_conexion_inicial_io(int socket) {
    if (recibir_codigo_operacion(socket) != CONEXION_IO) {
        // TODO Probablemente haya que matar solo al hilo. Revisar
        log_error_and_abort(logger, "Se ha recibido un código de operación inválido en el socket para inicializar un módulo de IO");
    }

    char * nombre_modulo = recibir_string(socket);
    // TODO: Mejorar nombre de variable; modulos_equivalentes refiere a todas las conexiones existentes con un módulo con el mismo nombre
    io_t * modulo = dictionary_get(modulos_io, nombre_modulo);
    if (modulo == NULL) {
        modulo = malloc(sizeof(io_t));
        modulo->instancias = list_create();
        modulo->procesos_en_espera = queue_create();
        dictionary_put(modulos_io, nombre_modulo, modulo);
    }

    log_info(logger, "Dispositivo IO conectado: %s", nombre_modulo);
    free(nombre_modulo);

    instancia_io_t * instancia = malloc(sizeof(instancia_io_t));
    instancia->estado = LIBRE;
    instancia->socket = socket;
    list_add(modulo->instancias, instancia);
    // TODO: Revisar si hay procesos en espera para esta IO, si hay, asignarle uno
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
    ejecutar_io_si_es_posible();
}

io_t * obtener_modulo_io(char * nombre_modulo) {
    return dictionary_get(modulos_io, nombre_modulo);
}

bool hay_procesos_esperando_io(char * nombre_modulo) {
    io_t * modulo = obtener_modulo_io(nombre_modulo);
    if (modulo == NULL) {
        return false;
    }
    return !queue_is_empty(modulo->procesos_en_espera);
}

void ejecutar_io_si_es_posible(char * nombre_modulo) {
    // TODO: Ver si hay alguna instancia disponible, ver si hay procesos esperando, si hay ambos, elegir el primero de cada uno y enviar mensaje
    if (hay_procesos_esperando_io(nombre_modulo)) {
        // TODO: Ver qué hacer
        return;
    }

    bool _esta_libre(void * ptr) {
        instancia_io_t * instancia = (instancia_io_t *)ptr;
        return instancia->estado == LIBRE;
    }

    instancia_io_t * instancia = list_find(modulo->instancias, _esta_libre);

    if (instancia == NULL) {
        // TODO: Ver qué hacer
        log_info(logger, "No hay instancias libres para ejecutar el IO");
        return;
    }

    instancia->estado = OCUPADO;
    proceso_en_espera_t * proceso_en_espera = queue_pop(modulo->procesos_en_espera);
    pcb_t * pcb = proceso_en_espera->proceso;
    uint32_t tiempo = proceso_en_espera->tiempo;
    free(proceso_en_espera);

    t_buffer * buffer = malloc(sizeof(t_buffer));
    if (buffer == NULL) {
        log_error_and_abort(logger, "No hay memoria suficiente para crear el buffer");
    }
    buffer->stream = malloc(sizeof(pcb->pid) + sizeof(tiempo));
    if (buffer->stream == NULL) {
        // TODO: Ver que pasa en este caso. Tal vez podemos mandar el proceso a EXIT en vez de abortar;
        log_error_and_abort(logger, "No hay memoria suficiente para crear el stream necesario");
    }
    buffer_add_uint32(buffer, pcb->pid);
    buffer_add_uint32(buffer, tiempo);

    t_paquete * paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = CONEXION_IO;
    paquete->buffer = buffer;

    uint32_t tamanio_a_enviar = buffer->size + sizeof(paquete->codigo_operacion) + sizeof(uint32_t);
    void * a_enviar = malloc(tamanio_a_enviar);
    int offset = 0;

    memcpy(a_enviar + offset, &(paquete->codigo_operacion), sizeof(paquete->codigo_operacion));
    offset += sizeof(paquete->codigo_operacion);
    memcpy(a_enviar + offset, &(paquete->buffer->size), sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    send(instancia->socket, a_enviar, tamanio_a_enviar, 0);

    free(a_enviar);
    buffer_destroy(buffer);
    free(paquete);
}
