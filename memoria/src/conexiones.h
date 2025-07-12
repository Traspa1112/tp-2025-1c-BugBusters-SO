#ifndef MEMORIA_CONEXIONES_H_

#define MEMORIA_CONEXIONES_H_

#include <cpu.h>
#include <kernel.h>
#include <pthread.h>
#include <utils/comunicaciones.h>
#include <utils/init.h>

int iniciar_servidor();
void finalizar_servidor(int server_socket_fd);
void * aceptar_nuevas_conexiones(void * server_socket_fd_ptr);
void handshake_cpu(int client_socket_fd);

#endif