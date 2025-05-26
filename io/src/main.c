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

    char * nombre = argv[1];
    log_info(logger, "Se recibio el nombre: %s", nombre);

    t_buffer * buffer = buffer_create(sizeof(uint32_t) + string_length(nombre) + 1);
    buffer_add_string(buffer, nombre);

    t_paquete * paquete = crear_paquete(CONEXION_IO, buffer);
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
        destruir_paquete(paquete_recibido);

        log_info(logger, "## PID: %d - Inicio de IO - Tiempo: %d", operacion.pid, operacion.tiempo);
        usleep(operacion.tiempo);

        t_buffer * buffer = buffer_create(sizeof(uint32_t));
        buffer_add_uint32(buffer, operacion.pid);

        t_paquete * paquete_enviado = crear_paquete(RESPUESTA_IO, buffer);
        ssize_t bytes_enviados = enviar_paquete(conexion_kernel, paquete_enviado, 0);

        if (bytes_enviados <= 0) {
            // TODO: Ver si hay que abortar
            log_error(logger, "Error al enviar la confirmación al kernel");
        }

        destruir_paquete(paquete_enviado);

        log_info(logger, "## PID: %d - Fin de IO", operacion.pid);
    }

    liberar();
    return 0;
}
