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

char *recibir_string(int socket) {
    uint32_t largo_string;
    // TODO Ver si usamos un sizeof del uint o de la variable por si cambiamos el tipo de dato
    bytes = recv(socket, &largo_string, sizeof(uint32_t), MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el largo del string");
    }
    char *string = malloc(largo_string);
    bytes = recv(socket, &string, largo_string, MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el string");
    }
    return string;
}
