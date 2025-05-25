#include <kernel/dispatch.h>
#include <cpu.h>
#include <utils/comunicaciones.h>
#include <utils/logs.h>
#include <pthread.h>
#include <stdbool.h>
#include <string.h>

/**
 * Socket de escucha de solicitudes de dispatch del Kernel
 */
static int fd_dispatch;

static void* hilo_dispatch(void* args) 
{
    for( ; ; ) {
        t_paquete* solicitud = recibir_paquete(fd_dispatch);
        if(solicitud == NULL) {
            // TODO quizas quiera loggear algo acá.
            log_error_and_abort(logger, "Fallo al obtener solicitud de dispatch");
            continue;
        }

        if(solicitud->codigo_operacion != DESPACHO_PROC) {
            enum codigo_operacion codigo_operacion = solicitud->codigo_operacion;
            destruir_paquete(solicitud);
            log_error_and_abort(logger, "Operacion inválida: \"%d\"", codigo_operacion);
            continue;
        }

        // Dispatch de procesos
        uint32_t id_proceso = buffer_read_uint32(solicitud->buffer);
        uint32_t pc = buffer_read_uint32(solicitud->buffer);
        estado_proceso_t* estado_proceso = despachar_proceso(id_proceso, pc);

        // TODO

        liberar_estado_proceso(estado_proceso);
    }

    return NULL;
}

static bool realizar_handshake(const char* id_cpu)
{
    size_t largo_id_cpu = strlen(id_cpu);
    t_buffer* buffer = buffer_create(sizeof(size_t)+largo_id_cpu+1);
    
    buffer_add_string(buffer, (char*)id_cpu);

    t_paquete* handshake = crear_paquete(CONEXION_CPU, buffer);

    ssize_t bytes_enviados = enviar_paquete(fd_dispatch, handshake, 0);
    // Nota: *buffer es destruido dentro de destruir_paquete();
    destruir_paquete(handshake);
   
    return bytes_enviados > 0;
}

void inicializar_cliente_dispatch(char* id_cpu, char* ip, char* puerto) 
{
    fd_dispatch = crear_conexion((char*)ip, (char*)puerto);
    // No es necesario revisar el socket porque crear_conexion() asegura que 
    // el socket está conectado.
    if(realizar_handshake(id_cpu) == false) {
        close(fd_dispatch);
        log_error_and_abort(logger, "Error al realizar handshake con la CPU");
    }

    pthread_t hilo;
    int error_code = pthread_create(&hilo, NULL, hilo_dispatch, NULL);
    if(error_code != 0) 
    {
        log_error_and_abort(logger, "Error al crear hilo de dispatch");
    }

    pthread_detach(hilo);
}