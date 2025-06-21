#ifndef MEMORIA_KERNEL_H_

#define MEMORIA_KERNEL_H_

#include <conexiones.h>
#include <utils/comunicaciones.h>

void * manejar_kernel(void * client_socket_fd_ptr);
void nuevo_proceso(t_paquete * paquete, int client_socket_fd);
void destruir_proceso(t_paquete * paquete, int client_socket_fd);
void memory_dump_proceso(t_paquete * paquete, int client_socket_fd);
void suspender_proceso(t_paquete * paquete, int client_socket_fd);
void dessuspender_proceso(t_paquete * paquete, int client_socket_fd);
void enviar_paquete_confirmacion_kernel(uint32_t pid, uint8_t exito, enum codigo_operacion codigo, int client_socket_fd);

#endif