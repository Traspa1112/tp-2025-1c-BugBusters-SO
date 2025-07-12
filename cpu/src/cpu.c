#include <cpu.h>
#include <utils/logs.h>
#include <pthread.h>
#include <string.h>
#include <stdlib.h>
#include <semaphore.h>
#include <instrucciones.h>
#include <memoria/mmu.h>
#include <memoria/memoria.h>

struct cpu
{
    /* ID del proceso ejecutando actualmente */
    uint32_t pid;
    /* Contador de programa / puntero de instrucción de la instrucción actual */
    uint32_t pc;
    /* Flag indicanto si hay alguna interrupción pendiente */
    bool interrupciones_pendientes;
    /* Información de la ultima syscall ejecutada */
    syscall_t *syscall;
    bool executing;
};

static struct cpu estado_cpu = { };

/* Signals a process is available to execute */
static sem_t process_allocated;
static sem_t cpu_disponible;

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
static void liberar_data_syscall_io(syscall_data_t *data)
{
    if (data == NULL)
    {
        return;
    }

    if (data->io.nombre_dispositivo != NULL)
    {
        free((void *)data->io.nombre_dispositivo);
    }

    free(data);
}

static syscall_data_t *crear_data_syscall_init_proc(char *nombre_archivo, uint32_t tamanio_proceso)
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

static void liberar_data_syscall_init_proc(syscall_data_t *data)
{
    if (data == NULL)
    {
        return;
    }

    if (data->init_proc.archivo_instrucciones != NULL)
    {
        free((void *)data->init_proc.archivo_instrucciones);
    }

    free(data);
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

static void cpu_configurar_syscall(syscall_t *syscall)
{
    liberar_syscall(estado_cpu.syscall);
    estado_cpu.syscall = syscall;
    estado_cpu.executing = false;
}

static syscall_data_t *crear_data_syscall_io(char *nombre_dispositivo, uint32_t tiempo_io)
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

static void inicializar_estado_cpu()
{
    if(estado_cpu.syscall != NULL)
    {
        liberar_syscall(estado_cpu.syscall);
    }

    estado_cpu.pid = -1;
    estado_cpu.interrupciones_pendientes = false;
    estado_cpu.syscall = NULL;
}

static void esperar_proceso_disponible()
{
    sem_wait(&process_allocated);
}

static void notificar_proceso_disponible()
{
    sem_post(&process_allocated);
}

static void esperar_cpu_disponible()
{
    sem_wait(&cpu_disponible);
}

static void notificar_cpu_disponible()
{
    sem_post(&cpu_disponible);
}

/**
 * ##########################################
 * # Interfaz con el cliente del dispatcher #
 * ##########################################
 */
/* */
estado_proceso_t *despachar_proceso(uint32_t id_proceso, uint32_t pc)
{
    // Esperar a CPU disponible
    esperar_cpu_disponible();

    estado_proceso_t *estado_proceso = malloc(sizeof(estado_proceso_t));
    if (estado_proceso == NULL)
    {
        log_error_and_abort(logger, "Error al asignar memoria al estado de proceso");
    }

    inicializar_estado_cpu();

    // Context switch
    estado_cpu.pid = id_proceso;
    estado_cpu.pc = pc;
    estado_cpu.interrupciones_pendientes = false;

    // Postear proceso con nuevo contexto de CPU
    notificar_proceso_disponible();

    // Esperar a que la CPU termine nuevamente, sea porque fue notificada de una interrupcion
    // O porque el proceso eligio salir.
    esperar_cpu_disponible();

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
        syscall_data_t *data = NULL;
        switch (estado_cpu.syscall->tipo)
        {
        case SYSCALL_IO:
        {
            data = crear_data_syscall_io((char *)estado_cpu.syscall->informacion->io.nombre_dispositivo, estado_cpu.syscall->informacion->io.tiempo);
            break;
        }
        case SYSCALL_INIT_PROC:
        {
            data = crear_data_syscall_init_proc((char *)estado_cpu.syscall->informacion->init_proc.archivo_instrucciones, estado_cpu.syscall->informacion->init_proc.tamanio);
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

    // Context switch
    estado_cpu.interrupciones_pendientes = true;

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
    // Quién diría que un NOOP no haría nada
}

/**
 * Ejecuta una escritura en memoria.
 */
static void cpu_ejecutar_write(uint32_t pid, const char * direccion_fisica, char *datos)
{
    uint32_t direccion_logica = (uint32_t)atoi(direccion_fisica);
    uint32_t desplazamiento;
    uint32_t marco = obtener_marco(pid, direccion_logica, &desplazamiento);

    log_info(logger, "PID: %d - Acción: ESCRIBIR - Dirección Física: %d:%d - Valor: %s", pid, marco, desplazamiento, datos);

    size_t tamanio_marco = memoria_tamanio_marco();
    char* contenido = (char*)malloc(sizeof(char) * tamanio_marco);
    size_t tamanio_datos = strlen(datos);
    while (tamanio_datos > 0)
    {
        strncpy(contenido, datos, tamanio_datos);
        size_t escrito;
        if(tamanio_datos == tamanio_marco && desplazamiento == 0)
        {
            escrito = memoria_escribir_marco(pid, marco, contenido);
        } else {
            escrito = memoria_escribir(pid, marco, desplazamiento, contenido);
        }
        
        if(escrito <= 0)
        {
            log_error_and_abort(logger, "Error al escribir. PID: %d - Dirección Física: %d:%d - Valor: %s", pid, marco, desplazamiento, contenido);
        }

        tamanio_datos -= escrito;
        direccion_logica += escrito;
        marco = obtener_marco(pid, direccion_logica, &desplazamiento);
    }
    free(contenido);
}

/**
 * Ejecuta la instrucción READ en memoria.
 */
static void cpu_ejecutar_read(uint32_t pid, const char *direccion, char *tamanio)
{
    uint32_t direccion_logica = (uint32_t)atoi(direccion);
    uint32_t desplazamiento;
    uint32_t marco = obtener_marco(pid, direccion_logica, &desplazamiento);
    uint32_t desplazamiento_original = desplazamiento;
    uint32_t marco_original = marco;

    size_t tamanio_datos = (size_t)atoi(tamanio);
    char* datos = malloc(tamanio_datos + 1);

    size_t tamanio_marco = memoria_tamanio_marco();
    char* posicion_actual = datos;
    while(tamanio_datos > 0)
    {
        size_t leido;
        if(tamanio_datos == tamanio_marco && desplazamiento == 0)
        {
            leido = memoria_leer_marco(pid, marco, posicion_actual);
        } else {
            leido = memoria_leer(pid, marco, desplazamiento, tamanio_datos, posicion_actual);
        }

        if(leido <= 0)
        {
            log_error_and_abort(logger, "Error al leer. PID: %d - Dirección Física: %d:%d", pid, marco, desplazamiento);
        }

        tamanio_datos -= leido;
        direccion_logica += leido;
        posicion_actual += leido;
        marco = obtener_marco(pid, direccion_logica, &desplazamiento);
    }

    // Cierro el string
    *posicion_actual = 0;

    log_info(logger, "PID: %d - Acción: LEER - Dirección Física: %d:%d - Valor: %s", pid, marco_original, desplazamiento_original, datos);
}

/**
 * Ejecuta la instrucción GOTO, que cambia el PC actual por el dado como argumento.
 */
static void cpu_ejecutar_goto(uint32_t pid, char *pc)
{
    uint32_t nuevo_pc = atoi(pc);

    // Resto 1 al PC asi cuando incremente queda el PC solicitado
    setear_program_counter(nuevo_pc - 1);
}

/**
 * Ejecuta una syscall de E/S (I/O) en el dispositivo, por el tiempo definido.
 *
 */
static void cpu_ejecutar_io(uint32_t pid, char *nombre_dispositivo, char *tiempo_io)
{
    uint32_t tiempo_io_int = atoi(tiempo_io);
    syscall_data_t *io_data = crear_data_syscall_io(nombre_dispositivo, tiempo_io_int);
    
    cpu_configurar_syscall(crear_syscall(SYSCALL_IO, io_data));
}

/**
 * Ejecuta una syscall para inicializar un nuevo proceso, dado su archivo de definicion y
 * el tamaño en memoria.
 */
static void cpu_ejecutar_init_proc(uint32_t pid, char *nombre_archivo, char *tamanio_proceso)
{
    uint32_t tamanio_proceso_int = atoi(tamanio_proceso);
    syscall_data_t *init_proc_data = crear_data_syscall_init_proc(nombre_archivo, tamanio_proceso_int);
    cpu_configurar_syscall(crear_syscall(SYSCALL_INIT_PROC, init_proc_data));
}

/**
 * Ejecuta la syscall de solicitud de volcado de memoria para el proceso actual.
 */
static void cpu_ejecutar_dump_memory(uint32_t pid)
{
    cpu_configurar_syscall(crear_syscall(SYSCALL_DUMP_MEMORY, NULL));
}

/**
 * Ejecuta la syscall para solicitar que el proceso actual se termine.
 */
static void cpu_ejecutar_exit(uint32_t pid)
{
    cpu_configurar_syscall(crear_syscall(SYSCALL_EXIT, NULL));
    tlb_limpiar();
}

static bool cargar_proxima_instruccion(instruccion_cpu_t *instruccion, t_list **argumentos)
{
    t_buffer *buffer = NULL;

    /* Buscar operacion con el PC actual */
    // Log obligatorio
    log_info(logger, "## PID: %d - FETCH - Program Counter: %d", estado_cpu.pid, estado_cpu.pc);

    bool fetch_ok = memoria_obtener_instruccion(estado_cpu.pc, &buffer);
    if (!fetch_ok)
    {
        if (buffer != NULL)
        {
            buffer_destroy(buffer);
        }

        log_error(logger, "Error al obtener instrucción en el PC: %d", estado_cpu.pc);
        return false;
    }

    /* Decodificar operacion */
    *instruccion = decodificar_instruccion(buffer, argumentos);
    if (buffer != NULL)
    {
        buffer_destroy(buffer);
    }

    return true;
}

static void log_ejecucion_instruccion(instruccion_cpu_t instruccion, t_list *argumentos)
{
    char* nombre_instruccion = obtener_nombre_instruccion(instruccion);
    char* lista_argumentos = obtener_lista_argumentos(argumentos);

    log_info(logger, "## PID: %d - Ejecutando: %s - %s", estado_cpu.pid, nombre_instruccion, lista_argumentos);

    free(lista_argumentos);
}

static bool ejecutar_instruccion(instruccion_cpu_t instruccion, t_list *argumentos)
{
    log_ejecucion_instruccion(instruccion, argumentos);

    switch (instruccion)
    {
    case INSTR_NOOP:
    {
        cpu_ejecutar_noop(estado_cpu.pid);
        break;
    }

    case INSTR_WRITE:
    {
        if (argumentos == NULL || list_size(argumentos) != 2)
        {
            log_error_and_abort(logger, "Instruccion inválida: WRITE sin argumentos");
        }

        char *direccion = (char *)list_get(argumentos, 0);
        char *arg_datos = (char *)list_get(argumentos, 1);

        /* Decode instruccion */

        log_info(logger, "## PID: %d - FETCH - Program Counter: %d", estado_cpu.pid, estado_cpu.pc);
        
        /* Executar instruccion */
        cpu_ejecutar_write(estado_cpu.pid, direccion, arg_datos);

        list_destroy_and_destroy_elements(argumentos, free);
        break;
    }

    case INSTR_READ:
    {
        if (argumentos == NULL || list_is_empty(argumentos))
        {
            log_error_and_abort(logger, "Instruccion inválida: READ sin argumentos");
        }
        /* Buscar operando a memoria */
        char *direccion = (char *)list_get(argumentos, 0);
        char *arg_tamanio = (char *)list_get(argumentos, 1);

        /* Executar instruccion */
        cpu_ejecutar_read(estado_cpu.pid, direccion, arg_tamanio);

        list_destroy_and_destroy_elements(argumentos, free);

        break;
    }

    case INSTR_GOTO:
    {
        if (argumentos == NULL || list_is_empty(argumentos))
        {
            log_error_and_abort(logger, "Instruccion inválida: GOTO sin argumentos");
        }

        char *nuevo_pc = (char *)list_get(argumentos, 0);

        /* Executar instruccion */
        cpu_ejecutar_goto(estado_cpu.pid, nuevo_pc);

        list_destroy_and_destroy_elements(argumentos, free);
        
        break;
    }

    case INSTR_IO:
    {
        if (argumentos == NULL || list_size(argumentos) != 2)
        {
            log_error_and_abort(logger, "Instruccion inválida: syscall IO sin argumentos");
        }

        char *nombre_dispositivo = (char *)list_get(argumentos, 0);
        char *tiempo = (char *)list_get(argumentos, 1);

        /* Executar instruccion */
        cpu_ejecutar_io(estado_cpu.pid, nombre_dispositivo, tiempo);

        list_destroy_and_destroy_elements(argumentos, free);

        break;
    }

    case INSTR_INIT_PROC:
    {
        if (argumentos == NULL || list_size(argumentos) != 2)
        {
            log_error_and_abort(logger, "Instruccion inválida: syscall IO sin argumentos");
        }

        char *nombre_archivo = (char *)list_get(argumentos, 0);
        char *tamanio_proceso = (char *)list_get(argumentos, 1);

        /* Executar instruccion */
        cpu_ejecutar_init_proc(estado_cpu.pid, nombre_archivo, tamanio_proceso);

        list_remove_and_destroy_element(argumentos, 0, free);
        break;
    }

    case INSTR_DUMP_MEMORY:
    {
        cpu_ejecutar_dump_memory(estado_cpu.pid);
        break;
    }

    case INSTR_EXIT:
    {
        cpu_ejecutar_exit(estado_cpu.pid);
        return false;
    }
    }
    return true;
}

static void *cpu(void *args)
{
    instruccion_cpu_t instruccion;
    t_list *argumentos = NULL;
    //char *id_cpu = (char *)args;

    inicializar_estado_cpu();

    notificar_cpu_disponible();

    for (;;)
    {
        // Esperar a proceso disponible
        esperar_proceso_disponible();

        for (;;)
        {
            // Obtener & decodificar instrucción siguiente
            if (!cargar_proxima_instruccion(&instruccion, &argumentos))
            {
                log_error_and_abort(logger, "Error al cargar instrucción");
            }

            // Ejecutar instruccion siguiente
            bool continua_proceso = ejecutar_instruccion(instruccion, argumentos);

            // Validar interrupciones
            if (!continua_proceso || hay_interrupciones_pendientes())
            {
                // Termina la ejecucion del proceso en el CPU e informa que está libre
                break;
            }

            incrementar_program_counter();
        }

        notificar_cpu_disponible();
    }

    return NULL;
}

pthread_t crear_hilo_cpu(void)
{
    pthread_t hilo;
    int error_code = pthread_create(&hilo, NULL, cpu, NULL);
    if (error_code != 0)
    {
        log_error_and_abort(logger, "Error al crear hilo de la CPU! Error: \"%s\"", strerror(error_code));
    }

    return hilo;
}