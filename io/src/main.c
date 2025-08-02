#include <commons/config.h>
#include <commons/log.h>
#include <commons/string.h>
#include <signal.h>
#include <utils/comunicaciones.h>
#include <utils/init.h>

char * ip_kernel;
char * puerto_kernel;

typedef struct {
    uint32_t pid;
    uint32_t tiempo;
} t_operacion_io;

int conexion_kernel;

static volatile int continuar_ejecutando = 1;

void manejar_interrupcion(int _) {
    if (continuar_ejecutando) {
        log_warning(logger, "[IO] Se ha solicitado la finalización del modulo por consola. Presione Ctrl+C nuevamente para finalizar instantaneamente");
        continuar_ejecutando = 0;
    } else {
        log_error_and_abort(logger, "[IO] El proceso ha sido forzosamente interrumpido por consola");
    }
}

int main(int argc, char * argv[]) {
    inicializar();

    ip_kernel = config_obtener_string_o_abortar("IP_KERNEL");
    puerto_kernel = config_obtener_string_o_abortar("PUERTO_KERNEL");
    conexion_kernel = crear_conexion(ip_kernel, puerto_kernel);
    log_trace(logger, "[IO] IP: %s, PUERTO: %s\n", ip_kernel, puerto_kernel);

    if (argc < 2) {
        log_error_and_abort(logger, "[IO] Ingresaste %d argumento%s. Los necesarios son 2\n", argc, argc == 1 ? "" : "s");
    }

    char * nombre = argv[1];
    log_trace(logger, "[IO] Se recibio el nombre: %s", nombre);

    t_buffer * buffer = buffer_create(sizeof(uint32_t) + string_length(nombre) + 1);
    buffer_add_string(buffer, nombre);

    t_paquete * paquete = crear_paquete(CONEXION_IO, buffer);
    ssize_t bytes_enviados = enviar_paquete(conexion_kernel, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[IO] Error al enviar el handshake al kernel");
        return EXIT_FAILURE;
    }

    signal(SIGINT, manejar_interrupcion);

    while (continuar_ejecutando) {
        log_trace(logger, "[IO] Instancia disponible. Esperando una nueva solicitud del kernel...");
        t_paquete * paquete_recibido = recibir_paquete(conexion_kernel);
        t_operacion_io operacion;

        if (paquete_recibido == NULL) {
            log_error(logger, "[IO] Conexión con kernel perdida o paquete nulo recibido");
            break;
        }
        if (paquete_recibido->codigo_operacion == SHUTDOWN_IO) {
            destruir_paquete(paquete_recibido);
            log_trace(logger, "[IO] El kernel solicito el fin de la ejecucion");
            break;
        }
        if (paquete_recibido->codigo_operacion != SOLICITUD_IO) {
            destruir_paquete(paquete_recibido);
            log_error_and_abort(logger, "[IO] Se ha recibido un código de operación inválido en el socket para recibir la solicitud del Kernel");
        }

        operacion.pid = buffer_read_uint32(paquete_recibido->buffer);
        operacion.tiempo = buffer_read_uint32(paquete_recibido->buffer);
        destruir_paquete(paquete_recibido);

        log_info(logger, "## PID: %u - Inicio de IO - Tiempo: %u", operacion.pid, operacion.tiempo);
        usleep(operacion.tiempo * 1000);

        t_buffer * buffer = buffer_create(sizeof(uint32_t) + sizeof(uint8_t));
        buffer_add_uint32(buffer, operacion.pid);

        if (continuar_ejecutando) {
            buffer_add_uint8(buffer, 1);
            log_info(logger, "## PID: %u - Fin de IO", operacion.pid);
        } else {
            buffer_add_uint8(buffer, 0);
            log_info(logger, "[IO] El proceso %u ha sido interrumpido por consola. Finalizando IO...", operacion.pid);
        }

        t_paquete * paquete_enviado = crear_paquete(RESPUESTA_IO, buffer);
        ssize_t bytes_enviados = enviar_paquete(conexion_kernel, paquete_enviado, 0);

        if (bytes_enviados <= 0) {
            log_error_and_abort(logger, "[IO] Error al enviar la confirmación al kernel");
            return EXIT_FAILURE;
        }

        destruir_paquete(paquete_enviado);
    }

    cerrar_conexion(conexion_kernel);
    liberar();
    return EXIT_SUCCESS;
}
