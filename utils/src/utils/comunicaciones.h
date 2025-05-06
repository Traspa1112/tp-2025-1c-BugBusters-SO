#ifndef UTILS_COMUNICACIONES_H
#define UTILS_COMUNICACIONES_H
#include <utils/init.h>

enum codigo_operacion recibir_codigo_operacion(int socket);
char * recibir_string(int socket);
t_paquete * crear_paquete(enum codigo_operacion, t_buffer * buffer);
void destruir_paquete(t_paquete * paquete);
ssize_t enviar_paquete(int socket, t_paquete * paquete, int flags);
t_paquete * recibir_paquete(socket);

#endif