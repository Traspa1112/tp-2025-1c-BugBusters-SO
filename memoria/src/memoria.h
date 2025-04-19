#ifndef MEMORIA_MAIN_H_

#define MEMORIA_MAIN_H_

#include <commons/string.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/init.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <pthread.h>

typedef struct  {
    int puerto_memoria;             // Puerto al cual otros módulos se deberán conectar con la memoria
    int tamanio_memoria;            // Tamaño expresado en bytes del espacio de usuario de la memoria.
    int tamanio_pagina;             // Tamaño de las páginas en bytes.
    int entradas_por_tabla;         // Cantidad de entradas de cada tabla de páginas.
    int cantidad_niveles;           // Cantidad de niveles de tablas de páginas
    int retardo_memoria;            // Tiempo en milisegundos que deberá esperarse antes de responder una petición de memoria
    char *direccion_archivo_swap;   // Path donde se encuentra el archivo de swapfile.bin
    int retardo_swap;               // Tiempo en milisegundos que deberá esperarse antes de responder una petición de SWAP
    char *log_level;                // Nivel de detalle máximo a mostrar. Compatible con log_level_from_string()
    char *direccion_carpeta_dump;   // Path donde se almacenarán los archivos de DUMP
} t_memconfig;

extern t_memconfig memconfig;

void cargar_configuraciones(void);
struct addrinfo* crear_direccion(char* ip, int puerto);
int crear_socket(struct addrinfo* server_info);
void* recibir_mensajes(void* socket_desc);
void escuchar_sockets_clientes(int server_socket_fd);

#endif