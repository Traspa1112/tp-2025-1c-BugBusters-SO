#ifndef UTILS_INIT_H_
#define UTILS_INIT_H_

#include <commons/config.h>
#include <commons/log.h>
#include <commons/string.h>
#include <errno.h>
#include <netdb.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdarg.h>
#include <utils/protocolo.h>


extern t_log *logger;
extern t_config *config;
extern char *nivel_log, *nombre_modulo;
extern int conexion;

t_config *iniciar_config(void);
void inicializar();
void liberar_conexion(int socket_cliente);
void liberar();
int crear_conexion(char *ip, char *puerto);
void log_error_and_abort(t_log * logger, const char * message, ...);
int crear_servidor_escucha(char * puerto, bool bloqueante);
int crear_servidor_escucha_con_config(char * config_asociada_al_puerto, bool bloqueante);
#endif