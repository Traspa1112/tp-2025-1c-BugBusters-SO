#include <commons/config.h>
#include <commons/log.h>
#include <commons/string.h>
#include <utils/init.c>

char *ip_kernel;
char *puerto_kernel;

typedef struct {
    uint32_t pid;
    uint32_t tiempo;
} t_operacion_io;

typedef struct {
    uint32_t nombre_length;
    char *nombre;
} t_dispositivo_io;

int conexion_kernel;

int main(int argc, char *argv[]) {
    inicializar();

    ip_kernel = config_get_string_value(config, "IP_KERNEL");
    puerto_kernel = config_get_string_value(config, "PUERTO_KERNEL");
    conexion_kernel = crear_conexion(ip_kernel, puerto_kernel);
    printf("IP: %s, PUERTO: %s\n", ip_kernel, puerto_kernel);

    if (argc < 2) {
        printf("Ingresaste %d argumento%s. Los necesarios son 2\n", argc, argc == 1 ? "" : "s");
        abort();
    }
    char *nombre = string_new();
    nombre = argv[1];

    log_info(logger, "Se recibio el nombre: %s", nombre);

    size_t bytes;

    t_dispositivo_io *dispositivo_io = malloc(sizeof(t_dispositivo_io));
    dispositivo_io->nombre_length = string_length(nombre);
    dispositivo_io->nombre = string_duplicate(nombre);

    t_buffer* buffer = buffer_create(sizeof(uint32_t) + dispositivo_io->nombre_length);
    buffer_add_string(buffer, dispositivo_io->nombre);

    free(dispositivo_io->nombre);
    free(dispositivo_io);
    
    t_paquete * paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = CONEXION_IO;
    paquete->buffer = buffer;

    uint32_t tamanio_a_enviar = buffer->size + sizeof(paquete->codigo_operacion) + sizeof(uint32_t);
    void * a_enviar = malloc(tamanio_a_enviar);
    int offset = 0;

    memcpy(a_enviar + offset, &(paquete->codigo_operacion), sizeof(paquete->codigo_operacion));
    offset += sizeof(paquete->codigo_operacion);
    memcpy(a_enviar + offset, &(paquete->buffer->size), sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    send(conexion_kernel, a_enviar, tamanio_a_enviar, 0);

    free(a_enviar);
    buffer_destroy(buffer);
    free(paquete);

    while (1) {
        t_paquete *paquete_recibido = malloc(sizeof(t_paquete));
        paquete_recibido->buffer = malloc(sizeof(t_buffer));

        bytes = recv(conexion_kernel, &(paquete_recibido->codigo_operacion), sizeof(enum codigo_operacion), MSG_WAITALL);
        if (bytes <= 0) {
            log_error(logger, "Error o conexion cerrada por el kernel");
            buffer_destroy(buffer);
            free(paquete_recibido);
            break;
        }
        
        bytes = recv(conexion_kernel, &(paquete_recibido->buffer->size), sizeof(uint32_t), MSG_WAITALL);
        if (bytes <= 0) {
            log_error(logger, "Error recibiendo tamaño del buffer");
            buffer_destroy(buffer);
            free(paquete_recibido);
            break;
        }
        
        paquete_recibido->buffer->stream = malloc(paquete_recibido->buffer->size);
        paquete_recibido->buffer->offset = 0;
        
        bytes = recv(conexion_kernel, paquete_recibido->buffer->stream, paquete_recibido->buffer->size, MSG_WAITALL);
        if (bytes <= 0) {
            log_error(logger, "Error recibiendo contenido del buffer");
            buffer_destroy(buffer);
            free(paquete_recibido);
            break;
        }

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
