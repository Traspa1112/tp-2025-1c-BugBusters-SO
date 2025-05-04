#include <io.h>


t_dictionary * modulos_io;

void init(){
    modulos_io = dictionary_create();
}

void manejar_conexion_inicial(int socket){
    if(recibir_codigo_operacion(socket) != CONEXION_IO){
        log_error_and_abort(logger, "Se ha recibido un código de operación inválido en el socket para inicializar un módulo de IO");
    }
    //TODO: Recibir el nombre del modulo
    char * nombre_modulo;
    //TODO: Mejorar nombre de variable; modulos_equivalentes refiere a todas las conexiones existentes con un módulo con el mismo nombre
    io_t * modulo = dictionary_get(modulos_io, nombre_modulo);
    if(modulo == NULL){
        modulo = malloc(sizeof(io_t));
        modulo->instancias = list_create();
        modulo->procesos_en_espera = queue_create();
        dictionary_put(modulos_io, nombre_modulo, modulo);
    }

    instancia_io_t * instancia = malloc(sizeof(instancia_io_t));
    instancia->estado = LIBRE;
    instancia->socket = socket;
    list_add(modulo->instancias, instancia);

    //TODO: Revisar si hay procesos en espera para esta IO, si hay, asignarle uno
}
