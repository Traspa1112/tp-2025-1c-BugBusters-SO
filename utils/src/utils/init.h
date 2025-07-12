#ifndef UTILS_INIT_H_
#define UTILS_INIT_H_

#include <commons/config.h>
#include <commons/string.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <utils/buffer.h>
#include <utils/config.h>
#include <utils/locks.h>
#include <utils/logs.h>

extern t_config * config;
extern char *nivel_log, *nombre_modulo;
extern int conexion;

t_config * iniciar_config(void);
void inicializar(char * identificador);

// TODO: Revisar si debería quedar acá
void liberar_conexion(int socket_cliente);

void liberar();
#endif