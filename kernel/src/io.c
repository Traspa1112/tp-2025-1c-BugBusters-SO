#include <io.h>


t_dictionary * modulos_io;

void init(){
    modulos_io = dictionary_create();
}

void manejar_conexion_inicial(int socket){
    if(recibir_codigo_operacion(socket) != CONEXION_IO){
        log_error_and_abort(logger, "Se ha recibido un código de operación inválido en el socket para inicializar un módulo de IO");
    }

    nombre_modulo = recibir_string(socket);
    //TODO: Mejorar nombre de variable; modulos_equivalentes refiere a todas las conexiones existentes con un módulo con el mismo nombre
    t_list * modulos_equivalentes = dictionary_get(modulos_io, nombre_modulo);
    if(modulos_equivalentes == NULL){
        modulos_equivalentes = list_create();
        dictionary_put(modulos_io, nombre_modulo, modulos_equivalentes);
    }
    io_t * modulo = malloc(sizeof(io_t));
    modulo->estado = LIBRE;
    modulo->socket = socket;
    list_add(modulos_equivalentes, modulo);
    free(nombre_modulo);
}

char * recibir_string(int socket) {
    uint32_t largo_string;
    //TODO Ver si usamos un sizeof del uint o de la variable por si cambiamos el tipo de dato
    bytes = recv(socket, &largo_string, sizeof(uint32_t), MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el largo del string");
    }
    char * string = malloc(largo_string);
    bytes = recv(socket, &string, largo_string, MSG_WAITALL);
    if (bytes <= 0) {
        log_error_and_abort(logger, "Error recibiendo el largo del string");
    }
    return string;
}

// TODO: Ver si conviene hacer una función para la lectura de bytes de un socket