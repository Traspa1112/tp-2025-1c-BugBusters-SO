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
#include <utils/protocolo.h>

t_config *iniciar_config(void);
void inicializar();
void liberar_conexion(int socket_cliente);
void liberar();
int crear_conexion(char *ip, char *puerto);

#endif