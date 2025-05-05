#ifndef UTILS_COMUNICACIONES_H
#define UTILS_COMUNICACIONES_H
#include <utils/init.h>

enum codigo_operacion recibir_codigo_operacion(int socket);
char *recibir_string(int socket);

#endif