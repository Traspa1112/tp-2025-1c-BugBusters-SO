#ifndef UTILS_COMUNICACIONES_H
#define UTILS_COMUNICACIONES_H
#include <utils/init.h>

enum codigo_operacion {
    CONEXION_IO,
    CONEXION_CPU,
    INTERRUPCION,
    CONEXION_MEMORIA,
    NUEVO_PROCESO,
    DESTRUIR_PROCESO,
    OBTENER_INSTRUCCION,
    ESCRITURA_LECTURA_USUARIO,
    MEMORY_DUMP,
    SUSPENSION_PROCESO,
    DESSUSPENSION_PROCESO,
    RESPUESTA_MEMORIA,
    CONEXION_KERNEL,
    SOLICITUD_IO,
    RESPUESTA_IO
};

typedef struct {
    enum codigo_operacion codigo_operacion;
    t_buffer * buffer;
} t_paquete;

int crear_conexion(char * ip, char * puerto);
int crear_servidor_escucha(char * puerto, bool bloqueante);
int crear_servidor_escucha_con_config(char * config_asociada_al_puerto, bool bloqueante);
t_paquete * crear_paquete(enum codigo_operacion codigo_operacion, t_buffer * buffer);
void destruir_paquete(t_paquete * paquete);
ssize_t enviar_paquete(int socket, t_paquete * paquete, int flags);
t_paquete * recibir_paquete(int socket);
#endif