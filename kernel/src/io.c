#include <io.h>


t_dictionary * modulos_io;

void init(){
    modulos_io = dictionary_create();
}

void manejar_conexion_inicial(int socket){
    if(recibir_codigo_operacion(socket) != CONEXION_IO){
        log_error_and_abort(logger, "Se ha recibido un código de operación inválido en el socket para inicializar un módulo de IO");
    }
    //TODO: Recivir el nombre del modulo
    char * nombre_modulo;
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
}