#ifndef MEMORIA_CPU_H_

#define MEMORIA_CPU_H_

#include <conexiones.h>
#include <memoria.h>
#include <utils/archivos.h>
#include <utils/buffer.h>
#include <utils/comunicaciones.h>

void * manejar_cpu(void * client_socket_fd_ptr);
void obtener_instruccion(int socket, t_paquete * paquete);
void acceso_tabla_paginas(int socket, t_paquete * paquete);
void escritura_usuario(int socket, t_paquete * paquete);
void lectura_usuario(int socket, t_paquete * paquete);
void lectura_pagina_completa(int socket, t_paquete * paquete);
void escritura_pagina_completa(int socket, t_paquete * paquete);
void handshake_cpu(int socket, t_paquete * paquete);
void enviar_paquete_confirmacion_cpu(int socket, t_buffer * buffer, enum codigo_operacion codigo);

#endif