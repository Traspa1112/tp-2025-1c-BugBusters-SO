#ifndef MEMORIA_CPU_H_

#define MEMORIA_CPU_H_

#include <conexiones.h>
#include <memoria.h>
#include <utils/archivos.h>
#include <utils/buffer.h>
#include <utils/comunicaciones.h>

void * manejar_cpu(void * client_socket_fd_ptr);
void obtener_instruccion(t_paquete * paquete);
void acceso_tabla_paginas(t_paquete * paquete);
void escritura_usuario(t_paquete * paquete);
void lectura_usuario(t_paquete * paquete);
void lectura_pagina_completa(t_paquete * paquete);
void escritura_pagina_completa(t_paquete * paquete);
void handshake_cpu(t_paquete * paquete);

#endif }