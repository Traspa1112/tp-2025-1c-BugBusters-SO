#include <conexiones.h>
#include <configuracion.h>
#include <memoria.h>
#include <swap.h>
#include <utils/comunicaciones.h>

int main(int argc, char * argv[]) {
    inicializar(NULL);
    inicializar_configuracion();
    inicializar_memoria();
    inicializar_swap();

    int server_socket_fd = iniciar_servidor();

    while (true) {
    }

    finalizar_memoria();
    finalizar_swap();
    finalizar_servidor(server_socket_fd);

    return EXIT_SUCCESS;
}