#include <utils/hello.h>
#include <commons/string.h>
#include <commons/log.h>
#include <commons/config.h>
#include <utils/init.c>

char *ip_kernel;
char *puerto_kernel;

int main(int argc, char *argv[]) {
    inicializar();

    ip_kernel = config_get_string_value(config, "IP_KERNEL");
	puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL");
    conexion = crear_conexion(ip_kernel, puerto_kernel);
    printf("IP: %s, PUERTO: %s\n", ip_kernel, puerto_kernel);

    printf("%d\n", argc);
    if (argc < 2) {
        printf("Ingresaste %d argumento%s. Los necesarios son 2\n", argc, argc == 1 ? "" : "s");
        abort();
    }
    char* nombre = string_new();
    nombre = argv[1];
    log_info(logger, "Se recibió el nombre: %s", nombre);
    log_info(logger, "## PID: <PID> - Inicio de IO - Tiempo: <TIEMPO_IO>");
    saludar(nombre);
    log_info(logger, "## PID: <PID> - Fin de IO");
    liberar();
    return 0;
}
