#ifndef UTILS_COMUNICACIONES_H
#define UTILS_COMUNICACIONES_H
#include <pthread.h>
#include <utils/init.h>
#include <utils/logs.h>

enum codigo_operacion {
    CONEXION_IO,
    CONEXION_CPU_DISPATCH,
    CONEXION_CPU_INTERRUPT,
    CONEXION_CPU_MEMORIA, // TODO: Revisar si esto es correcto, debería haber un OPCode por operación
    INTERRUPCION,
    CONEXION_MEMORIA,
    NUEVO_PROCESO,
    DESTRUIR_PROCESO,
    OBTENER_INSTRUCCION,
    ESCRITURA_LECTURA_USUARIO,
    MEMORY_DUMP,
    RESPUESTA_MEMORIA,
    CONEXION_KERNEL,
    SOLICITUD_IO,
    RESPUESTA_IO,
    SOLICITUD_EJECUCION_CPU,
    SOLICITUD_CREACION_PROCESO_EN_MEMORIA,
    RESPUESTA_CREACION_PROCESO_EN_MEMORIA,
    SOLICITUD_ENVIO_PROCESO_A_SWAP,
    RESPUESTA_ENVIO_PROCESO_A_SWAP,
    SOLICITUD_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL,
    RESPUESTA_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL,
    CPU_INTERRUPCION,
    CPU_FINALIZO_PROC,
    CPU_SYSCALL
};

typedef struct {
    enum codigo_operacion codigo_operacion;
    t_buffer * buffer;
} t_paquete;

typedef struct {
    int socket_escucha;
    void * (*manejador_conexion_inicial)(void *);
} argumentos_escuchar_nuevas_conexiones;

int crear_conexion(char * ip, char * puerto);
int crear_servidor_escucha(char * puerto, bool bloqueante);
int crear_servidor_escucha_con_config(char * config_asociada_al_puerto, bool bloqueante);
void * escuchar_nuevas_conexiones(void * _argumentos);
void crear_servidor_con_config_y_escuchar(char * config_asociada_al_puerto, void * (*manejador_conexion_inicial)(void *));
t_paquete * crear_paquete(enum codigo_operacion codigo_operacion, t_buffer * buffer);
void destruir_paquete(t_paquete * paquete);
ssize_t enviar_paquete(int socket, t_paquete * paquete, int flags);
t_paquete * recibir_paquete(int socket);
#endif