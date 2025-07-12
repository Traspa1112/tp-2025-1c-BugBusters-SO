#include <kernel/interrupciones.h>
#include <cpu.h>
#include <utils/comunicaciones.h>
#include <pthread.h>
#include <string.h>

static int fd_interrupciones;

static void* hilo_interrupciones(void* args) 
{
    (void)args;

    for( ; ; ) {
        t_paquete* solicitud = recibir_paquete(fd_interrupciones);
        if(solicitud == NULL) {
            log_error_and_abort(logger, "Fallo al obtener solicitud de interrupcción");
            continue;
        }

        if(solicitud->codigo_operacion != SOLICITUD_DESALOJO_PROCESO) {
            enum codigo_operacion codigo_operacion = solicitud->codigo_operacion;
            destruir_paquete(solicitud);
            log_error_and_abort(logger, "Operacion de interrupción inválida: \"%d\"", codigo_operacion);
            continue;
        }

        // Log requerido
        log_info(logger, "## Llega interrupción al puerto Interrupt");
        uint32_t pid = buffer_read_uint32(solicitud->buffer);

        // Notificar interrupción
        bool interrupcion_notificada = notificar_interrupcion(pid);
        destruir_paquete(solicitud);
        if(!interrupcion_notificada) {
            log_warning(logger, "Interrupción no notificada para el proceso %d", pid);
        }

        t_buffer* buffer = buffer_create(sizeof(uint32_t)+sizeof(uint8_t));
        buffer_add_uint32(buffer, pid);
        buffer_add_uint8(buffer, interrupcion_notificada ? 1 : 0);

        solicitud = crear_paquete(RESPUESTA_DESALOJO_PROCESO, buffer);
        enviar_paquete(fd_interrupciones, solicitud, 0);
        destruir_paquete(solicitud);
    }

    return NULL;
}

void crear_hilo_interrupciones(char* ip, char* puerto)
{
    fd_interrupciones = crear_conexion(ip, puerto);
    // No es necesario revisar el socket porque crear_conexion() asegura que 
    // el socket está conectado.

    pthread_t hilo;
    int error_code = pthread_create(&hilo, NULL, hilo_interrupciones, NULL);
    if(error_code != 0)
    {
        log_error_and_abort(logger, "Error al crear hilo de interrupciones! Error: \"%s\"",  strerror(error_code));
    }

    pthread_detach(hilo);
}