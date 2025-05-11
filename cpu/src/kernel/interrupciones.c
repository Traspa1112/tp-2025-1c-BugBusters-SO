#include <kernel/interrupciones.h>
#include <cpu.h>
#include <utils/comunicaciones.h>
#include <pthread.h>

static int fd_interrupciones;
static int hilo_interrupciones_ref;

static void* hilo_interrupciones(void* args) 
{
    for( ; ; ) {
        t_paquete* solicitud = recibir_paquete(fd_interrupciones);
        if(solicitud == NULL) {
            log_error_and_abort(logger, "Fallo al obtener solicitud de interrupcción");
            continue;
        }

        if(solicitud->codigo_operacion != INTERRUPCION) {
            enum codigo_operacion codigo_operacion = solicitud->codigo_operacion;
            destruir_paquete(solicitud);
            log_error_and_abort(logger, "Operacion de interrupción inválida: \"%d\"", codigo_operacion);
            continue;
        }

        // Log requerido
        log_info(logger, "## Llega interrupción al puerto Interrupt");
        uint32_t id_proceso = buffer_read_uint32(solicitud->buffer);

        // Notificar interrupción
        bool interrupcion_notificada = notificar_interrupcion(id_proceso);
        destruir_paquete(solicitud);
        if(!interrupcion_notificada) {
            log_warning(logger, "Interrupción no notificada para el proceso %d", id_proceso);
        }
    }

    return NULL;
}

void inicializar_interrupciones(const char* ip, const char* puerto)
{
    fd_interrupciones = crear_conexion((char*)ip, (char*)puerto);
    // No es necesario revisar el socket porque crear_conexion() asegura que 
    // el socket está conectado.

    pthread_t hilo;
    hilo_interrupciones_ref = pthread_create(&hilo, NULL, hilo_interrupciones, NULL);
}