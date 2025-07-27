#ifndef UTILS_COMUNICACIONES_H
#define UTILS_COMUNICACIONES_H
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <utils/init.h>
#include <utils/logs.h>

enum codigo_operacion {
    CONEXION_IO,
    CONEXION_CPU_DISPATCH,
    RESPUESTA_CONEXION_CPU_DISPATCH,
    CONEXION_CPU_INTERRUPT,
    RESPUESTA_CONEXION_CPU_INTERRUPT,
    CONEXION_CPU_MEMORIA,
    RESPUESTA_CONEXION_CPU_MEMORIA,
    SOLICITUD_NUEVA_INSTRUCCION,
    RESPUESTA_NUEVA_INSTRUCCION,
    SOLICITUD_ACCESO_TABLA_PAGINAS,
    RESPUESTA_ACCESO_TABLA_PAGINAS,
    SOLICITUD_ESCRITURA_USUARIO,
    RESPUESTA_ESCRITURA_USUARIO,
    SOLICITUD_LECTURA_USUARIO,
    RESPUESTA_LECTURA_USUARIO,
    SOLICITUD_LECTURA_PAGINA_COMPLETA,
    RESPUESTA_LECTURA_PAGINA_COMPLETA,
    SOLICITUD_ESCRITURA_PAGINA_COMPLETA,
    RESPUESTA_ESCRITURA_PAGINA_COMPLETA,
    CONEXION_KERNEL_MEMORIA,
    RESPUESTA_CONEXION_KERNEL_MEMORIA,
    SOLICITUD_IO,
    RESPUESTA_IO,
    SOLICITUD_EJECUCION_CPU,
    SOLICITUD_CREACION_PROCESO_EN_MEMORIA,
    RESPUESTA_CREACION_PROCESO_EN_MEMORIA,
    SOLICITUD_ENVIO_PROCESO_A_SWAP,
    RESPUESTA_ENVIO_PROCESO_A_SWAP,
    SOLICITUD_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL,
    RESPUESTA_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL,
    SOLICITUD_DESTRUCCION_PROCESO,
    RESPUESTA_DESTRUCCION_PROCESO,
    SOLICITUD_MEMORY_DUMP,
    RESPUESTA_MEMORY_DUMP,
    CPU_INTERRUPCION,
    CPU_FINALIZO_PROC,
    CPU_SYSCALL_INIT_PROC,
    CPU_SYSCALL_IO,
    CPU_SYSCALL_DM,
    SOLICITUD_DESALOJO_PROCESO,
    RESPUESTA_DESALOJO_PROCESO,
    SOLICITUD_DATOS_MEMORIA,
    RESPUESTA_DATOS_MEMORIA,
    SHUTDOWN_MEMORIA,
    SHUTDOWN_IO,
    SHUTDOWN_CPU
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
ssize_t enviar_handshake(int socket, enum codigo_operacion opCode);
ssize_t enviar_paquete(int socket, t_paquete * paquete, int flags);
t_paquete * recibir_paquete(int socket);
void cerrar_conexion(int fd);
#endif