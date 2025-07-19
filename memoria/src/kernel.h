#ifndef MEMORIA_KERNEL_H_

#define MEMORIA_KERNEL_H_

#include <conexiones.h>
#include <memoria.h>
#include <swap.h>
#include <utils/comunicaciones.h>
#include <utils/locks.h>

void * manejar_kernel(void * client_socket_fd_ptr);
void nuevo_proceso(int socket, t_paquete * paquete);
void destruir_proceso(int socket, t_paquete * paquete);
void memory_dump_proceso(int socket, t_paquete * paquete);
void suspender_proceso(int socket, t_paquete * paquete);
void dessuspender_proceso(int socket, t_paquete * paquete);
void enviar_paquete_confirmacion_kernel(int socket, uint32_t pid, uint8_t exito, enum codigo_operacion codigo);

#endif