#include <cpu.h>
#include <utils/logs.h>
#include <pthread.h>
#include <string.h>
#include <stdlib.h>
#include <semaphore.h>
#include <instrucciones.h>
#include <memoria/memoria.h>

struct cpu
{
    uint32_t pid;
    uint32_t pc;
    bool interrupciones_pendientes;
    syscall_t *syscall;
};

static struct cpu estado_cpu = {.interrupciones_pendientes = false};
static pthread_mutex_t mutex_cpu;

//
static sem_t cpu_disponible;
static sem_t context_switch;

/*
    ##################
    # INTERRUPCIONES #
    ##################
*/
static bool hay_interrupciones_pendientes()
{
    return estado_cpu.interrupciones_pendientes;
}

/*
    ###################
    # Program counter #
    ###################
*/
static void incrementar_program_counter()
{
    estado_cpu.pc++;
}

static void setear_program_counter(uint32_t pc)
{
    estado_cpu.pc = pc;
}

/**
 *  ###################
 *  #     syscalls    #
 *  ###################
 */
static void cpu_configurar_syscall(syscall_t* syscall)
{

}

static syscall_data_t *crear_data_syscall_io(char* nombre_dispositivo, uint32_t tiempo_io)
{
    syscall_data_t *informacion = malloc(sizeof(syscall_data_t));
    if (informacion == NULL)
    {
        log_error_and_abort(logger, "Error al asignar memoria para la informacion de la syscall");
    }

    if (nombre_dispositivo == NULL)
    {
        free(informacion);
        log_error_and_abort(logger, "Informacion de la syscall no disponible");
    }

    char *copia_nombre_dispositivo = malloc(strlen(nombre_dispositivo) + 1);
    if (copia_nombre_dispositivo == NULL)
    {
        free(informacion);
        log_error_and_abort(logger, "Error al crear la informacion de la syscall");
    }

    strcpy(copia_nombre_dispositivo, nombre_dispositivo);

    informacion->io.nombre_dispositivo = nombre_dispositivo;
    informacion->io.tiempo = tiempo_io;

    return informacion;
}

static void liberar_data_syscall_io(syscall_data_t* data)
{
    if(data == NULL)
    {
        return;
    }

    if (data->io.nombre_dispositivo != NULL)
    {
        free((void *)data->io.nombre_dispositivo);
    }

    free(data);
}

static syscall_data_t *crear_data_syscall_init_proc(char* nombre_archivo, uint32_t tamanio_proceso)
{
    if (nombre_archivo == NULL)
    {
        log_error_and_abort(logger, "Informacion de la syscall no disponible");
    }

    syscall_data_t *informacion = malloc(sizeof(syscall_data_t));
    if (informacion == NULL)
    {
        log_error_and_abort(logger, "Error al asignar memoria para la informacion de la syscall");
    }

    char *archivo_instrucciones = malloc(strlen(nombre_archivo) + 1);
    if (archivo_instrucciones == NULL)
    {
        free(informacion);
        log_error_and_abort(logger, "Error al crear la informacion de la syscall");
    }

    strcpy(archivo_instrucciones, nombre_archivo);

    informacion->init_proc.archivo_instrucciones = archivo_instrucciones;
    informacion->init_proc.tamanio = tamanio_proceso;

    return informacion;
}

static void liberar_data_syscall_init_proc(syscall_data_t* data)
{
    if(data == NULL)
    {
        return;
    }

    if (data->init_proc.archivo_instrucciones != NULL)
    {
        free((void *)data->init_proc.archivo_instrucciones);
    }

    free(data);
}

static syscall_t *crear_syscall(tipo_syscall_t tipo, syscall_data_t *data)
{
    syscall_t *syscall = (syscall_t *)malloc(sizeof(syscall_t));
    syscall = malloc(sizeof(syscall_t));
    if (syscall == NULL)
    {
        log_error_and_abort(logger, "Error al asignar memoria para la respuesta de estado de proceso");
    }

    syscall->tipo = tipo;
    syscall->informacion = data;

    return syscall;
}

static void liberar_syscall(syscall_t *syscall)
{
    if (syscall == NULL)
    {
        return;
    }

    switch (syscall->tipo)
    {
    case SYSCALL_IO:
    {
        liberar_data_syscall_io(syscall->informacion);
        syscall->informacion = NULL;

        break;
    }

    case SYSCALL_INIT_PROC:
    {
        liberar_data_syscall_init_proc(syscall->informacion);
        syscall->informacion = NULL;
        break;
    }

    default:
        break;
    }

    free(syscall);
}

/**
 * ##########################################
 * # Interfaz con el cliente del dispatcher #
 * ##########################################
 */
 /* */
estado_proceso_t *despachar_proceso(uint32_t id_proceso, uint32_t pc)
{
    estado_proceso_t *estado_proceso = malloc(sizeof(estado_proceso_t));
    if (estado_proceso == NULL)
    {
        log_error_and_abort(logger, "Error al asignar memoria al estado de proceso");
    }

    /* Espero a que la CPU este disponible para operar */
    int error_code = sem_wait(&cpu_disponible);
    if (error_code != 0)
    {
        estado_proceso->pid = id_proceso;
        estado_proceso->pc = pc;
        estado_proceso->motivo = ERROR;

        return estado_proceso;
    }

    error_code = pthread_mutex_lock(&mutex_cpu);
    if (error_code != 0)
    {
        estado_proceso->pid = id_proceso;
        estado_proceso->pc = pc;
        estado_proceso->motivo = ERROR;

        return estado_proceso;
    }

    // Context switch
    estado_cpu.pid = id_proceso;
    estado_cpu.pc = pc;

    error_code = pthread_mutex_unlock(&mutex_cpu);
    if (error_code != 0)
    {
        estado_proceso->pid = id_proceso;
        estado_proceso->pc = pc;
        estado_proceso->motivo = ERROR;

        return estado_proceso;
    }

    // Notificar context switch al thread del CPU
    error_code = sem_post(&context_switch);
    if (error_code != 0)
    {
        estado_proceso->pid = id_proceso;
        estado_proceso->pc = pc;
        estado_proceso->motivo = ERROR;

        return estado_proceso;
    }

    // Espero a que la CPU este disponible otra vez
    error_code = sem_wait(&cpu_disponible);
    if (error_code != 0)
    {
        estado_proceso->pid = id_proceso;
        estado_proceso->pc = pc;
        estado_proceso->motivo = ERROR;

        return estado_proceso;
    }

    estado_proceso->pid = estado_cpu.pid;
    estado_proceso->pc = estado_cpu.pc;
    if (estado_cpu.interrupciones_pendientes)
    {
        estado_proceso->motivo = MOTIVO_INTERRUPCION;
    }

    if (estado_cpu.syscall != NULL)
    {
        estado_proceso->motivo = MOTIVO_SYSCALL;
    }

    syscall_t *syscall;
    if (estado_cpu.syscall != NULL)
    {
        syscall_data_t* data = NULL;
        switch (estado_cpu.syscall->tipo)
        {
        case SYSCALL_IO:
        {
            data = crear_data_syscall_io((char*)estado_cpu.syscall->informacion->io.nombre_dispositivo, estado_cpu.syscall->informacion->io.tiempo);
            break;
        }
        case SYSCALL_INIT_PROC:
        {
            data = crear_data_syscall_init_proc((char*)estado_cpu.syscall->informacion->init_proc.archivo_instrucciones, estado_cpu.syscall->informacion->init_proc.tamanio);
            break;
        }
        default:
            break;
        }

        syscall = crear_syscall(estado_cpu.syscall->tipo, data);
    }

    estado_proceso->syscall = syscall;

    return estado_proceso;
}

void liberar_estado_proceso(estado_proceso_t *estado_proceso)
{
    if (estado_proceso == NULL)
    {
        return;
    }

    if (estado_proceso->syscall != NULL)
    {
        liberar_syscall(estado_proceso->syscall);

        estado_proceso->syscall = NULL;
    }

    free(estado_proceso);
}

bool notificar_interrupcion(uint32_t pid)
{
    if (estado_cpu.pid != pid)
    {
        return false;
    }

    int error_code = pthread_mutex_lock(&mutex_cpu);
    if (error_code != 0)
    {
        return false;
    }

    // Context switch
    estado_cpu.interrupciones_pendientes = true;

    error_code = pthread_mutex_unlock(&mutex_cpu);
    if (error_code != 0)
    {
        return false;
    }

    return true;
}

/**
 *  ##############################
 *  # Ejecución de instrucciones #
 *  ##############################
 * */

/**
 * Ejecuta la instrucción NOOP
 */
static inline void cpu_ejecutar_noop(uint32_t pid)
{
    // Log obligatorio
    log_info(logger, "## PID: %d - Ejecutando: NOOP", pid);
    // Quién diría que un NOOP no haría nada
    incrementar_program_counter();
}

/**
 * Ejecuta una escritura en memoria.
 */
static void cpu_ejecutar_write(uint32_t pid, char* direccion, char *datos)
{
    // Log obligatorio
    log_info(logger, "## PID: %d - Ejecutando: WRITE - %s,%s", pid, direccion, datos);
    // TODO
    incrementar_program_counter();
}

/**
 * Ejecuta la instrucción READ en memoria.
 */
static void cpu_ejecutar_read(uint32_t pid, char* direccion, char* tamanio)
{
    // Log obligatorio
    log_info(logger, "## PID: %d - Ejecutando: READ - %s,%s", pid, direccion, tamanio);
    // TODO
    incrementar_program_counter();
}

/**
 * Ejecuta la instrucción GOTO, que cambia el PC actual por el dado como argumento.
 */
static void cpu_ejecutar_goto(uint32_t pid, char* pc)
{
    // Log obligatorio
    log_info(logger, "## PID: %d - Ejecutando: GOTO - %s", pid, pc);
    uint32_t nuevo_pc = atoi(pc);
    setear_program_counter(nuevo_pc);
}

/**
 * Ejecuta una syscall de E/S (I/O) en el dispositivo, por el tiempo definido.
 *
 */
static void cpu_ejecutar_io(uint32_t pid, char *nombre_dispositivo, char* tiempo_io)
{
    // Log obligatorio
    log_info(logger, "## PID: %d - Ejecutando: IO - %s,%s", pid, nombre_dispositivo, tiempo_io);
    uint32_t tiempo_io_int = atoi(tiempo_io);
    syscall_data_t* io_data = crear_data_syscall_io(nombre_dispositivo, tiempo_io_int);
    cpu_configurar_syscall(crear_syscall(SYSCALL_IO, io_data));
    incrementar_program_counter();
}

/**
 * Ejecuta una syscall para inicializar un nuevo proceso, dado su archivo de definicion y
 * el tamaño en memoria.
 */
static void cpu_ejecutar_init_proc(uint32_t pid, char *nombre_archivo, char* tamanio_proceso)
{
    // Log obligatorio
    log_info(logger, "## PID: %d - Ejecutando: INIT_PROC - %s,%s", pid, nombre_archivo, tamanio_proceso);
    uint32_t tamanio_proceso_int = atoi(tamanio_proceso);
    syscall_data_t* init_proc_data = crear_data_syscall_init_proc(nombre_archivo, tamanio_proceso_int);
    cpu_configurar_syscall(crear_syscall(SYSCALL_INIT_PROC, init_proc_data));
    incrementar_program_counter();
}

/**
 * Ejecuta la syscall de solicitud de volcado de memoria para el proceso actual.
 */
static void cpu_ejecutar_dump_memory(uint32_t pid)
{
    // Log obligatorio
    log_info(logger, "## PID: %d - Ejecutando: DUMP_MEMORY", pid);
    cpu_configurar_syscall(crear_syscall(SYSCALL_DUMP_MEMORY, NULL));
    incrementar_program_counter();
}

/**
 * Ejecuta la syscall para solicitar que el proceso actual se termine.
 */
static void cpu_ejecutar_exit(uint32_t pid)
{
    // Log obligatorio
    log_info(logger, "## PID: %d - Ejecutando: EXIT", pid);
    cpu_configurar_syscall(crear_syscall(SYSCALL_EXIT, NULL));
    incrementar_program_counter();
}

static void inicializar_estado_cpu()
{
    if (pthread_mutex_init(&mutex_cpu, NULL) != 0)
    {
        log_error_and_abort(logger, "Fallo la creacion del mutex del estado del CPU");
    }

    if (sem_init(&context_switch, 0, 0) != 0)
    {
        log_error_and_abort(logger, "Fallo la creacion del semáforo de cambio de contexto del CPU");
    }

    if (sem_init(&cpu_disponible, 0, 1) != 0)
    {
        log_error_and_abort(logger, "Fallo la creacion del semáforo de CPU disponible");
    }
}

static void ejecutar_proceso(int pc, int pid, char* id_cpu)
{
    t_buffer *buffer;
    instruccion_cpu_t instruccion;
    uint32_t frame;
    t_list *argumentos;

    while (true)
    {
        /* Buscar operacion con el PC actual */
        // Log obligatorio
        log_info(logger, "## PID: %d - FETCH - Program Counter: %d", pid, pc);
        bool fetch_ok = memoria_obtener_instruccion(pc, &buffer);
        if (!fetch_ok)
        {
            log_error_and_abort(logger, "Error al obtener instrucción en el PC: %d", pc);
        }

        /* Decodificar operacion */
        instruccion = decodificar_instruccion(buffer, &argumentos);
        buffer = NULL;

        switch (instruccion)
        {
        case INSTR_NOOP:
        {
            cpu_ejecutar_noop(pid);
            break;
        }

        case INSTR_WRITE:
        {
            if (argumentos == NULL || list_size(argumentos) != 2)
            {
                log_error_and_abort(logger, "Instruccion inválida: WRITE sin argumentos");
            }

            char* direccion = (char *)list_get(argumentos, 0);
            char* arg_datos = (char *)list_get(argumentos, 1);

            /* Decode instruccion */

            log_info(logger, "## PID: %d - FETCH - Program Counter: %d", pid, pc);

            direccion = obtener_direccion_fisica(pid, direccion);

            /* Executar instruccion */
            cpu_ejecutar_write(pid, direccion, arg_datos);

            list_remove_and_destroy_element(argumentos, 1, free);
            break;
        }

        case INSTR_READ:
        {
            if (argumentos == NULL || list_is_empty(argumentos))
            {
                log_error_and_abort(logger, "Instruccion inválida: READ sin argumentos");
            }
            /* Buscar operando a memoria */
            char* direccion = (char *)list_get(argumentos, 0);
            char* arg_tamanio = (char *)list_get(argumentos, 1);

            /* Executar instruccion */
            cpu_ejecutar_read(pid, direccion, arg_tamanio);

            break;
        }

        case INSTR_GOTO:
        {
            if (argumentos == NULL || list_is_empty(argumentos))
            {
                log_error_and_abort(logger, "Instruccion inválida: GOTO sin argumentos");
            }

            char* nuevo_pc = (char *)list_get(argumentos, 0);

            /* Executar instruccion */
            cpu_ejecutar_goto(pid, nuevo_pc);

            break;
        }

        case INSTR_IO:
        {
            if (argumentos == NULL || list_size(argumentos) != 2)
            {
                log_error_and_abort(logger, "Instruccion inválida: syscall IO sin argumentos");
            }

            char* nombre_dispositivo = (char *)list_get(argumentos, 0);
            char* tiempo = (char *)list_get(argumentos, 1);

            /* Executar instruccion */
            cpu_ejecutar_io(pid, nombre_dispositivo, tiempo);

            list_remove_and_destroy_element(argumentos, 0, free);

            // TODO clean

            return;
            break;
        }

        case INSTR_INIT_PROC:
        {
            if (argumentos == NULL || list_size(argumentos) != 2)
            {
                log_error_and_abort(logger, "Instruccion inválida: syscall IO sin argumentos");
            }

            char* nombre_archivo = (char *)list_get(argumentos, 0);
            char* tamanio_proceso = (char *)list_get(argumentos, 1);

            /* Executar instruccion */
            cpu_ejecutar_init_proc(pid, nombre_archivo, tamanio_proceso);

            list_remove_and_destroy_element(argumentos, 0, free);
            break;
        }

        case INSTR_DUMP_MEMORY:
        {
            cpu_ejecutar_dump_memory(pid);
            break;
        }

        case INSTR_EXIT:
        {
            cpu_ejecutar_exit(pid);
            break;
        }
        }

        // Limpio la lista de argumentos antes de recibir la proxima instrucción
        if (argumentos != NULL)
        {
            list_destroy_and_destroy_elements(argumentos, free);
            argumentos = NULL;
        }

        /* Validar interrupciones */
        if (hay_interrupciones_pendientes())
        {
            log_debug(logger, "Se interrumpió al proceso PID: %d(PC: %d) en la CPU %s", pid, pc, id_cpu);
            break;
        }
    }
}

static void *correr_cpu(void *args)
{
    char *id_cpu = (char *)args;

    inicializar_estado_cpu();

    for (;;)
    {
        // Esperar al cambio de contexto
        sem_wait(&context_switch);

        int error_code = pthread_mutex_lock(&mutex_cpu);
        if (error_code != 0)
        {
            log_error_and_abort(logger, "Error al bloquear el mutex del estado de CPU %s. Error = \"%s\"", id_cpu, strerror(error_code));
        }

        // Context switch
        int pid = estado_cpu.pid;
        int pc = estado_cpu.pc;

        /* Limpio el flag de interrupciones pendientes, que ya tendria que haberse manejado */
        estado_cpu.interrupciones_pendientes = false;

        error_code = pthread_mutex_unlock(&mutex_cpu);
        if (error_code != 0)
        {
            log_error_and_abort(logger, "Error al desbloquear el mutex del estado de CPU %s. Error = \"%s\"", id_cpu, strerror(error_code));
        }

        log_debug(logger, "Solicitud de despacho recibida por CPU %s. PID: %d - PC: %d", id_cpu, pid, pc);

        // Una vez que el proceso termine (por llamar a una syscall, o por interrupcion) ya podemos señalizar que esta disponible el CPU
        ejecutar_proceso(pc, pid, id_cpu);

        sem_post(&cpu_disponible);
    }

    return NULL;
}

pthread_t crear_hilo_cpu(char *id_cpu)
{
    char *copia_id_cpu = malloc(strlen(id_cpu) + 1);
    if (copia_id_cpu == NULL)
    {
        log_error_and_abort(logger, "No se pudo crear variable para el nombre de la CPU");
    }

    strcpy(copia_id_cpu, (const char *)id_cpu);

    pthread_t hilo;
    int error_code = pthread_create(&hilo, NULL, correr_cpu, copia_id_cpu);
    if (error_code != 0)
    {
        free(copia_id_cpu);
        log_error_and_abort(logger, "Error al crear hilo de la CPU! Error: \"%s\"", strerror(error_code));
    }

    return hilo;
}