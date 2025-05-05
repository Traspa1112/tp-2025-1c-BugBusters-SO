#include <io.h>

t_dictionary *modulos_io;

void init() {
    modulos_io = dictionary_create();
}

void manejar_conexion_inicial_io(int socket) {
    if (recibir_codigo_operacion(socket) != CONEXION_IO) {
        // TODO Probablemente haya que matar solo al hilo. Revisar
        log_error_and_abort(logger, "Se ha recibido un código de operación inválido en el socket para inicializar un módulo de IO");
    }

    char *nombre_modulo = recibir_string(socket);
    // TODO: Mejorar nombre de variable; modulos_equivalentes refiere a todas las conexiones existentes con un módulo con el mismo nombre
    io_t *modulo = dictionary_get(modulos_io, nombre_modulo);
    if (modulo == NULL) {
        modulo = malloc(sizeof(io_t));
        modulo->instancias = list_create();
        modulo->procesos_en_espera = queue_create();
        dictionary_put(modulos_io, nombre_modulo, modulo);
    }

    log_info(logger, "Dispositivo IO conectado: %s", nombre_modulo);
    free(nombre_modulo);

    instancia_io_t *instancia = malloc(sizeof(instancia_io_t));
    instancia->estado = LIBRE;
    instancia->socket = socket;
    list_add(modulo->instancias, instancia);
    // TODO: Revisar si hay procesos en espera para esta IO, si hay, asignarle uno
}

void usar_io(pcb_t *pcb, char *nombre_io, uint32_t tiempo) {
    io_t *modulo = dictionary_get(modulos_io, nombre_io);
    if (modulo == NULL) {
        // TODO: Enviar el proceso a exit
    }
    // TODO: Bloquear el proceso
    proceso_en_espera_t *proceso_en_espera = malloc(sizeof(proceso_en_espera_t));
    if (proceso_en_espera == NULL) {
        // TODO: Mejorar el nombre
        log_error_and_abort(logger, "No hay memoria suficiente para crear el elemento de la lista pendiente de io");
    }

    proceso_en_espera->proceso = pcb;
    proceso_en_espera->tiempo = tiempo;

    queue_push(modulo->procesos_en_espera, proceso_en_espera);
    ejecutar_io_si_es_posible();
}

void ejecutar_io_si_es_posible() {
    // TODO: Ver si hay alguna instancia disponible, ver si hay procesos esperando, si hay ambos, elegir el primero de cada uno y enviar mensaje

    t_buffer *buffer = malloc(sizeof(buffer));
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
}
