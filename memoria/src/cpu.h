#ifndef MEMORIA_CPU_H_

#define MEMORIA_CPU_H_

#include <utils/comunicaciones.h>
#include <utils/archivos.h>
#include <utils/buffer.h>
#include <conexiones.h>
#include <memoria.h>

void* manejar_cpu(void* client_socket_fd_ptr);
void obtener_instruccion(t_paquete* paquete, int client_socket_fd);
void escritura_lectura_usuario(t_paquete* paquete, int client_socket_fd);

#endif