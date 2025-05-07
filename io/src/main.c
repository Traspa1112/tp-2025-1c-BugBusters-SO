#include <commons/config.h>
#include <commons/log.h>
#include <commons/string.h>
#include <utils/comunicaciones.h>
#include <utils/init.c>

char * ip_kernel;
char * puerto_kernel;

typedef struct {
    uint32_t pid;
    uint32_t tiempo;
} t_operacion_io;

typedef struct {
    uint32_t nombre_length;
    char * nombre;
} t_dispositivo_io;

int conexion_kernel;

int main(int argc, char * argv[]) {
    inicializar();

    ip_kernel = config_get_string_value(config, "IP_KERNEL");
    puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL");
    conexion_kernel = crear_conexion(ip_kernel, puerto_kernel);
    printf("IP: %s, PUERTO: %s\n", ip_kernel, puerto_kernel);

    if (argc < 2) {
        printf("Ingresaste %d argumento%s. Los necesarios son 2\n", argc, argc == 1 ? "" : "s");
        abort();
    }
    char * nombre = string_new();
    nombre = argv[1];

    log_info(logger, "Se recibio el nombre: %s", nombre);

    size_t bytes;

    t_dispositivo_io * dispositivo_io = malloc(sizeof(t_dispositivo_io));
    dispositivo_io->nombre_length = string_length(nombre);
    dispositivo_io->nombre = string_duplicate(nombre);

    t_buffer * buffer = buffer_create(sizeof(uint32_t) + dispositivo_io->nombre_length);
    buffer_add_string(buffer, dispositivo_io->nombre);

    free(dispositivo_io->nombre);
    free(dispositivo_io);

    // t_paquete * paquete = crear_paquete(CONEXION_IO, buffer);
    t_paquete * paquete = malloc(sizeof(t_paquete));
    if (paquete == NULL) {
        log_error_and_abort(logger, "No hay memoria suficiente para crear el paquete");
    }
    paquete->codigo_operacion = CONEXION_IO;
    paquete->buffer = buffer;
    ssize_t bytes_enviados = enviar_paquete(conexion_kernel, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        // TODO Ver si hay que abortar
        log_error(logger, "Error al enviar el handshake al kernel");
    }

    while (1) {
        t_paquete * paquete_recibido = recibir_paquete(conexion_kernel);
        t_operacion_io operacion;

        operacion.pid = buffer_read_uint32(paquete_recibido->buffer);
        operacion.tiempo = buffer_read_uint32(paquete_recibido->buffer);

        log_info(logger, "## PID: %d - Inicio de IO - Tiempo: %d", operacion.pid, operacion.tiempo);

        usleep(operacion.tiempo * 1000);

        // TODO: Ver cómo comunico que fue exitoso
        int respuesta = 1;
        bytes = send(conexion_kernel, &respuesta, sizeof(int), 0);

        log_info(logger, "## PID: %d - Fin de IO", operacion.pid);

        buffer_destroy(buffer);
        free(paquete_recibido);
    }

    liberar();
    return 0;
}
