#include <kernel/despachos.h>

void * procesar_despachos(void * _socket) {
    int socket = *((int *)_socket);
    free(_socket);
    log_debug(logger, "[CPU-KERNEL-DESPACHOS] Se ha creado un hilo para manejar los despachos. Socket asociado: %d", socket);

    while (true) {
        t_paquete * peticion = recibir_paquete(socket);
        // TODO: Imkementar
    }
}