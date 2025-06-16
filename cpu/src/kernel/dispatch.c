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

static uint32_t calcular_tamanio_buffer_respuesta(estado_proceso_t* estado_proceso)
{
    uint32_t tamanio = 0;

    /* PID */
    tamanio += (uint32_t)sizeof(uint32_t);
    /* PC */
    tamanio += (uint32_t)sizeof(uint32_t);
    /* MOTIVO del desalojo */
    tamanio += (uint32_t)sizeof(motivo_desalojo_t);

    if(estado_proceso->motivo == MOTIVO_SYSCALL)
    {
        /* Tipo de syscall */
        tamanio += (uint32_t)sizeof(tipo_syscall_t);
        switch (estado_proceso->syscall->tipo)
        {
        case SYSCALL_IO:
            /* TIEMPO de IO */
            tamanio += (uint32_t)sizeof(uint32_t);
            /** NOMBRE del dispositivo IO */
            tamanio += (uint32_t)strlen(estado_proceso->syscall->informacion->io.nombre_dispositivo);
            break;

        case SYSCALL_INIT_PROC:
            /* Tamaño del proceso */
            tamanio += (uint32_t)sizeof(uint32_t);
            /** NOMBRE del archivo de instrucciones */
            tamanio += (uint32_t)strlen(estado_proceso->syscall->informacion->init_proc.archivo_instrucciones);
            break;
        
        default:
            break;
        }
    }

    return tamanio;
}

static t_paquete* crear_respuesta(estado_proceso_t* estado_proceso)
{
    t_buffer* buffer = buffer_create(calcular_tamanio_buffer_respuesta(estado_proceso));

    buffer_add_uint32(buffer, estado_proceso->pid);
    buffer_add_uint32(buffer, estado_proceso->pc);
    buffer_add(buffer, (void*)estado_proceso->motivo, (uint32_t)sizeof(motivo_desalojo_t));
    if(estado_proceso->motivo == MOTIVO_SYSCALL)
    {
        buffer_add(buffer, (void*)estado_proceso->syscall->tipo, (uint32_t)sizeof(tipo_syscall_t));
        switch (estado_proceso->syscall->tipo)
        {
        case SYSCALL_IO:
            /* TIEMPO de IO */
            buffer_add_uint32(buffer, estado_proceso->syscall->informacion->io.tiempo);

            /** NOMBRE del dispositivo IO */
            buffer_add_string(buffer, (char*)estado_proceso->syscall->informacion->io.nombre_dispositivo);
    
            break;

        case SYSCALL_INIT_PROC:
            /* Tamaño del proceso */
            buffer_add_uint32(buffer, estado_proceso->syscall->informacion->init_proc.tamanio);
            /** NOMBRE del archivo de instrucciones */
            buffer_add_string(buffer, (char*)estado_proceso->syscall->informacion->init_proc.archivo_instrucciones);

            break;
        
        default:
            break;
        }
    }

    return crear_paquete(SOLICITUD_EJECUCION_CPU,  buffer);
}

static void enviar_respuesta(t_paquete* respuesta)
{
    ssize_t enviados = enviar_paquete(fd_dispatch, respuesta, 0);
    if(enviados <= 0)
    {
        log_error(logger, "Error al enviar respuesta de dispatch");
    }
}

static void* hilo_dispatch(void* args) 
{
    for( ; ; ) {
        t_paquete* solicitud = recibir_paquete(fd_dispatch);
        if(solicitud == NULL) {
            // TODO quizas quiera loggear algo acá.
            log_error_and_abort(logger, "Fallo al obtener solicitud de dispatch");
            continue;
        }

        if(solicitud->codigo_operacion != SOLICITUD_EJECUCION_CPU) {
            enum codigo_operacion codigo_operacion = solicitud->codigo_operacion;
            destruir_paquete(solicitud);
            log_error_and_abort(logger, "Operacion inválida: \"%d\"", codigo_operacion);
            continue;
        }

        // Dispatch de procesos
        uint32_t id_proceso = buffer_read_uint32(solicitud->buffer);
        uint32_t pc = buffer_read_uint32(solicitud->buffer);
        destruir_paquete(solicitud);
        estado_proceso_t* estado_proceso = despachar_proceso(id_proceso, pc);

        t_paquete* respuesta = crear_respuesta(estado_proceso);
        enviar_respuesta(respuesta);
        
        destruir_paquete(respuesta);

        liberar_estado_proceso(estado_proceso);
    }

    return NULL;
}

static bool realizar_handshake(const char* id_cpu)
{
    size_t largo_id_cpu = strlen(id_cpu);
    t_buffer* buffer = buffer_create(sizeof(size_t)+largo_id_cpu+1);
    
    buffer_add_string(buffer, (char*)id_cpu);

    t_paquete* handshake = crear_paquete(CONEXION_CPU_DISPATCH, buffer);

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