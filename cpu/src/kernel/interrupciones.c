#include <cpu.h>
#include <kernel/interrupciones.h>
#include <pthread.h>
#include <string.h>
#include <utils/comunicaciones.h>

static int fd_interrupciones;

void * procesar_interrupciones(void * _socket) {
    int socket = *((int *)_socket);
    free(_socket);
    log_debug(logger, "[CPU-KERNEL-DESPACHOS] Se ha creado un hilo para manejar las interrupciones. Socket asociado: %d", socket);

    while (true) {
        t_paquete * peticion = recibir_paquete(socket);
        // TODO: Imkementar
    }
}