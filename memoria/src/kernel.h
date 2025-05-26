#ifndef MEMORIA_KERNEL_H_

#define MEMORIA_KERNEL_H_

#include <utils/comunicaciones.h>
#include <conexiones.h>

void* manejar_kernel(void* client_socket_fd_ptr);
void nuevo_proceso(t_paquete* paquete, int client_socket_fd);
void destruir_proceso(t_paquete* paquete, int client_socket_fd);
void memory_dump_proceso(t_paquete* paquete, int client_socket_fd);

#endif