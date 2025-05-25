#include <cpu.h>
#include <utils/logs.h>
#include <commons/collections/queue.h>
#include <pthread.h>
#include <string.h>
#include <stdlib.h>

static t_queue* mailbox_procesos;

struct solicitud_proceso {
    uint32_t id_proceso;
    uint32_t pc;
    resultado_dispatch_t estado;
};

struct cpu 
{
    uint32_t id_proceso;
    uint32_t pc;
    bool interrupciones_pendientes;
};

static struct cpu estado_cpu = { .interrupciones_pendientes = false };
static pthread_mutex_t mutex_cpu;

static bool hay_interrupciones_pendientes() 
{
    return false;
}

bool notificar_interrupcion(uint32_t id_proceso) 
{
    return false;
}

resultado_dispatch_t despachar_proceso(uint32_t id_proceso, uint32_t pc) 
{
    return DISPATCH_CPU_BUSY;
}

static void enviar_solicitud_despacho(uint32_t id_proceso, uint32_t pc) 
{
    struct solicitud_proceso* solicitud = (struct solicitud_proceso*)malloc(sizeof(struct solicitud_proceso));
    if(solicitud == NULL)
    {
        // TODO que dilema.
        return;
    }

    solicitud->id_proceso = id_proceso;
    solicitud->pc = pc;
    solicitud->estado = DISPATCH_EN_PROGRESO;

    queue_push(mailbox_procesos, (void*)solicitud);
}

static void recibir_solicitud_despacho(struct solicitud_proceso* const solicitud) 
{
    struct solicitud_proceso* mensaje = (struct solicitud_proceso*)queue_pop(mailbox_procesos);
    solicitud->id_proceso = mensaje->id_proceso;
    solicitud->pc = mensaje->pc;
    solicitud->estado = mensaje->estado;

    free(mensaje);
}

static void responder_estado_proceso(const struct solicitud_proceso* respuesta) 
{

}

static void inicializar_estado_cpu() 
{
    if(pthread_mutex_init(&mutex_cpu, NULL) != 0) 
    {
        log_error_and_abort(logger, "Fallo la creacion del mutex del estado del CPU");
        return;
    }   

    mailbox_procesos = queue_create();
}

static void* correr_cpu(void* args) 
{
    char* id_cpu = (char*)args;
    struct solicitud_proceso proceso_actual;
    bool puede_cambiar_pc;

    for( ; ; ) 
    {
        recibir_solicitud_despacho(&proceso_actual);

        log_debug(logger, "Solicitud de despacho recibida por CPU %s. PID: %d - PC: %d", id_cpu, proceso_actual.id_proceso, proceso_actual.pc);

        while (true)
        {
            puede_cambiar_pc = true;
            /* Buscar operacion con el PC actual */

            /* Decodificar operacion */

            /* Buscar operandos (si hay) */

            /* Executar instruccion */

            /* Validar interrupciones */
            if(hay_interrupciones_pendientes()) 
            {
                proceso_actual.estado = DISPATCH_CPU_INTERRUPTED;
                log_debug(logger, "Se interrumpió al proceso PID: %d(PC: %d) en la CPU %s", proceso_actual.id_proceso, proceso_actual.pc, id_cpu);
                break;
            }

            if(puede_cambiar_pc)
            {
                proceso_actual.pc++;
            }
        }
        
        responder_estado_proceso(&proceso_actual);
    }

    return NULL;
}

pthread_t crear_hilo_cpu(char* id_cpu)
{
    char* copia_id_cpu = malloc(strlen(id_cpu) + 1);
    if(copia_id_cpu == NULL)
    {
        log_error_and_abort(logger, "No se pudo crear variable para el nombre de la CPU");
    }

    strcpy(copia_id_cpu, (const char*)id_cpu);

    pthread_t hilo;
    int error_code = pthread_create(&hilo, NULL, correr_cpu, copia_id_cpu);
    if(error_code != 0)
    {
        free(copia_id_cpu);
        log_error_and_abort(logger, "Error al crear hilo de la CPU! Error: \"%s\"", strerror(error_code));
    }

    return hilo;
}