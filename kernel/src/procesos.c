#include <procesos.h>

pthread_mutex_t lock_lista_procesos;
t_list * procesos;

pthread_mutex_t lock_procesos_nuevos;
void * procesos_nuevos;

pthread_mutex_t lock_procesos_listos;
void * procesos_listos;

pthread_mutex_t lock_procesos_susp_listos;
void * procesos_susp_listos;

planificador_largo_plazo_t planificador_largo_plazo;
planificador_mediano_plazo_t planificador_mediano_plazo;
planificador_corto_plazo_t planificador_corto_plazo;

atomic_int pid = 0;
sem_t hay_procesos_pendientes;
pthread_mutex_t lock_cantidad_procesos_pendientes;
uint32_t cantidad_procesos_pendientes = 0;

char * ip_memoria;
char * puerto_memoria;

uint64_t _obtener_tiempo_en_estado_actual(uint64_t tiempo_actual, uint64_t tiempo_inicio_estado) {
    return tiempo_actual - tiempo_inicio_estado;
    // return (tiempo_actual->tv_sec - tiempo_inicio_estado->tv_sec) + (tiempo_actual->tv_usec - tiempo_inicio_estado->tv_usec) / 1e6;
}

void loggear_estado_sistema() {
    if (logger->detail <= LOG_LEVEL_TRACE) {
        void * __appendear_estado_proceso(void * _str, void * _pcb) {
            char * str = (char *)_str;
            pcb_t * pcb = (pcb_t *)_pcb;
            char * nuevo_str = malloc(strlen(str) + 19);

            sprintf(nuevo_str, "%s%3d:%s; ", str, pcb->pid, estado_proceso[pcb->estado]);
            free(str);
            return nuevo_str;
        }
        char * log_estados = malloc(strlen("[CPU-PROCESOS] Estado global sistema(Proceso:Estado): ") + 1);
        strcpy(log_estados, "[CPU-PROCESOS] Estado global sistema(Proceso:Estado): ");

        // Se que esto puede producir un RC pero las consecuencias del mismo no justifican la complegidad necesaria para evitarlo
        log_estados = list_fold(procesos, log_estados, __appendear_estado_proceso);
        log_trace(logger, "%s", log_estados);
        free(log_estados);
    }
}

void cambiar_estado(pcb_t * proceso, enum estado_proceso estado_nuevo) {
    log_info(logger, "## (%u) Pasa del estado %s al estado %s", proceso->pid, estado_proceso[proceso->estado], estado_proceso[estado_nuevo]);
    uint64_t tiempo_actual = get_timestamp_ms();

    uint64_t tiempo_en_estado = _obtener_tiempo_en_estado_actual(tiempo_actual, proceso->timestamp_inicio_estado_actual);

    if (proceso->estado == EXEC) {
        mutex_lock_or_error(&(proceso->lock_flag_desalojo));
        if (proceso->flag_desalojo) {
            mutex_unlock_or_error(&(proceso->lock_flag_desalojo));
            proceso->acumulador_tiempo_desalojo += (double)tiempo_en_estado;
        } else {
            mutex_unlock_or_error(&(proceso->lock_flag_desalojo));
            proceso->tiempo_real_ejecutado_anterior = (double)tiempo_en_estado + proceso->acumulador_tiempo_desalojo;
            proceso->acumulador_tiempo_desalojo = 0;
        }
    }

    proceso->mt[proceso->estado] += tiempo_en_estado;
    proceso->me[estado_nuevo] += 1;
    proceso->estado = estado_nuevo;
    proceso->timestamp_inicio_estado_actual = tiempo_actual;

    loggear_estado_sistema();
}

void cambiar_estado_con_lock(pcb_t * proceso, enum estado_proceso estado_nuevo) {
    mutex_lock_or_error(&(proceso->lock_estado));
    cambiar_estado(proceso, estado_nuevo);
    mutex_unlock_or_error(&(proceso->lock_estado));
}

void crear_proceso_nuevo(char * nombre_archivo_codigo_fuente, uint32_t tamanio_proceso) {
    pcb_t * proceso_nuevo = malloc(sizeof(pcb_t));

    if (proceso_nuevo == NULL) {
        log_error_and_abort(logger, "[KERNEL] No se pudo crear el proceso nuevo por falta de memoria");
    }

    proceso_nuevo->pid = pid++;
    if (pthread_mutex_init(&(proceso_nuevo->lock_estado), NULL) != 0) {
        // Abortamos dado que el no poder iniciar un mutex implica un error más allá de nuestro control
        log_error_and_abort(logger, "[KERNEL] Se ha producido un error al inicializar el mutex_lock para el proceso nuevo. Error: %s", strerror(errno));
    }

    proceso_nuevo->nombre_archivo_codigo_fuente = string_duplicate(nombre_archivo_codigo_fuente);
    proceso_nuevo->estado = NEW;
    proceso_nuevo->espacio_memoria = tamanio_proceso;
    proceso_nuevo->tiempo_real_ejecutado_anterior = -1;
    proceso_nuevo->timestamp_inicio_estado_actual = get_timestamp_ms();
    proceso_nuevo->estimacion_actual = -1;
    proceso_nuevo->pc = 0;
    proceso_nuevo->flag_desalojo = false;
    proceso_nuevo->acumulador_tiempo_desalojo = 0;

    mutex_init_or_error(&(proceso_nuevo->lock_flag_desalojo));

    pthread_cond_init(&proceso_nuevo->cond_bloqueado, NULL);
    mutex_init_or_error(&(proceso_nuevo->lock_condicion_bloqueado));
    proceso_nuevo->cancelar_suspension = false;
    sem_init_or_error(&(proceso_nuevo->sem_hilo_suspension_iniciado), 0, 0);
    sem_init_or_error(&(proceso_nuevo->sem_hilo_suspension_seteado), 0, 0);

    memset(proceso_nuevo->me, 0, sizeof(proceso_nuevo->me));
    memset(proceso_nuevo->mt, 0, sizeof(proceso_nuevo->mt));
    proceso_nuevo->me[NEW] = 1;

    log_info(logger, "## (%u) Se crea el proceso - Estado: NEW", proceso_nuevo->pid);

    planificador_largo_plazo.manejar_proceso_nuevo(proceso_nuevo);
}

void _crear_lista_global_de_procesos() {
    procesos = list_create();
    if (pthread_mutex_init(&lock_lista_procesos, NULL) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el mutex_lock para la lista de procesos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Largo Plazo: Se inicializó la colección general de procesos como una lista");
}

void init_planificadores() {
    char * config_algoritmo_corto_plazo = "ALGORITMO_CORTO_PLAZO";

    if (!config_has_property(config, config_algoritmo_corto_plazo)) {
        log_error_and_abort(logger, "La configuracion %s es requerida", config_algoritmo_corto_plazo);
    }

    char * algoritmo_corto_plazo = config_get_string_value(config, config_algoritmo_corto_plazo);

    if (string_equals_ignore_case(algoritmo_corto_plazo, "FIFO")) {
        planificador_corto_plazo = planificador_corto_plazo_fifo;
    } else if (string_equals_ignore_case(algoritmo_corto_plazo, "SJF")) {
        planificador_corto_plazo = planificador_corto_plazo_sjf;
    } else if (string_equals_ignore_case(algoritmo_corto_plazo, "SRT")) {
        planificador_corto_plazo = planificador_corto_plazo_srt;
    }

    char * config_algoritmo_largo_mediano_plazo = "ALGORITMO_INGRESO_A_READY";

    if (!config_has_property(config, config_algoritmo_largo_mediano_plazo)) {
        log_error_and_abort(logger, "La configuracion %s es requerida", config_algoritmo_largo_mediano_plazo);
    }

    char * algoritmo_largo_mediano_plazo = config_get_string_value(config, config_algoritmo_largo_mediano_plazo);

    if (string_equals_ignore_case(algoritmo_largo_mediano_plazo, "FIFO")) {
        planificador_largo_plazo = planificador_largo_plazo_fifo;
        planificador_mediano_plazo = planificador_mediano_plazo_fifo;
    } else if (string_equals_ignore_case(algoritmo_largo_mediano_plazo, "PMCP")) {
        planificador_largo_plazo = planificador_largo_plazo_pmcp;
        planificador_mediano_plazo = planificador_mediano_plazo_pmcp;
    }

    free(algoritmo_corto_plazo);
    free(algoritmo_largo_mediano_plazo);

    _crear_lista_global_de_procesos();
    planificador_largo_plazo.inicializar_estructuras();
    planificador_mediano_plazo.inicializar_estructuras();
    planificador_corto_plazo.inicializar_estructuras();

    if (sem_init(&(hay_procesos_pendientes), 0, 0) != 0) {
        // El no poder inicializar un semáforo representa un error más allá de nuestro control. Decidimos abortar toda la ejecución.
        log_error_and_abort(logger, "[KERNEL-PROCESOS]: Se ha producido un error al inicializar el semaforo de procesos_pendientes que gestiona la finalizacion del sistema. Error: %s", strerror(errno));
    }
    mutex_init_or_error(&lock_cantidad_procesos_pendientes);
}

void ingresar_procesos_si_es_posible() {
    planificador_mediano_plazo.verificar_si_puede_ingresar_proceso_susp_listo();

    // Sólo deben ingresar procesos a READY desde la cola de NEW cuando ya no queden procesos esperando en SUSP_READY
    if (!(planificador_mediano_plazo.hay_procesos_esperando_para_ingresar)()) {
        planificador_largo_plazo.verificar_si_puede_ingresar_proceso_nuevo();
    }
}

void ejecutar_procesos_si_es_posible() {
    cpu_t * cpu_a_utilizar;
    pcb_t * proceso;

    mutex_lock_or_error(&lock_procesos_listos);
    mutex_lock_or_error(&lock_cpus);
    while ((planificador_corto_plazo).hay_procesos_esperando_ejecutar() && hay_cpus_libres()) {
        cpu_a_utilizar = obtener_cpu_disponible();
        mutex_lock_or_error(&(cpu_a_utilizar->lock_estado));
        cpu_a_utilizar->estado = CPU_OCUPADO;
        mutex_unlock_or_error(&(cpu_a_utilizar->lock_estado));

        proceso = planificador_corto_plazo.obtener_siguiente_proceso_a_ejecutar();
        proceso->cpu = cpu_a_utilizar;

        cambiar_estado_con_lock(proceso, EXEC);

        ejecutar_proceso_en_cpu(proceso, cpu_a_utilizar);
    }
    mutex_unlock_or_error(&lock_procesos_listos);
    mutex_unlock_or_error(&lock_cpus);
}

void leer_configuracion_memoria() {
    ip_memoria = config_obtener_string_o_abortar("IP_MEMORIA");
    puerto_memoria = config_obtener_string_o_abortar("PUERTO_MEMORIA");
}

int inicializar_conexion_memoria() {
    int socket = crear_conexion(ip_memoria, puerto_memoria);

    ssize_t bytes_enviados = enviar_handshake(socket, CONEXION_KERNEL_MEMORIA);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[KERNEL-MEMORIA] Error al enviar el handshake a la memoria");
    }

    log_trace(logger, "[KERNEL-MEMORIA] Se ha iniciado el handshake con memoria, esperando respuesta...");
    t_paquete * paquete = recibir_paquete(socket);
    if (paquete->codigo_operacion != RESPUESTA_CONEXION_KERNEL_MEMORIA) {
        log_error_and_abort(logger, "[KERNEL-MEMORIA] Error al realizar el handshake. Se esperaba %d, se recibió %d", RESPUESTA_CONEXION_KERNEL_MEMORIA, paquete->codigo_operacion);
    }
    destruir_paquete(paquete);
    log_trace(logger, "[KERNEL-MEMORIA] Handshake con memoria completado!");

    return socket;
}

void finalizar_sistema_memoria() {
    int socket = crear_conexion(ip_memoria, puerto_memoria);
    if (!enviar_handshake(socket, SHUTDOWN_MEMORIA)) {
        log_error(logger, "[KERNEL] No se pudo enviar la señal de SHUTDOWN a memoria con FD socket %d", socket);
    }
    close(socket);
}

bool _comunicacion_con_memoria_para_creacion_proceso(pcb_t * proceso) {
    int socket_memoria = inicializar_conexion_memoria();

    t_buffer * buffer = buffer_create(sizeof(proceso->pid) + sizeof(proceso->espacio_memoria) + buffer_calculate_string_size_on_buffer(proceso->nombre_archivo_codigo_fuente));
    buffer_add_uint32(buffer, proceso->pid);
    buffer_add_uint32(buffer, proceso->espacio_memoria);
    buffer_add_string(buffer, proceso->nombre_archivo_codigo_fuente);

    t_paquete * paquete = crear_paquete(SOLICITUD_CREACION_PROCESO_EN_MEMORIA, buffer);

    ssize_t bytes_enviados = enviar_paquete(socket_memoria, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        // TODO Ver si hay que abortar
        log_error(logger, "[KERNEL-MEMORIA] Error al solicitar la creacion del proceso [%d] en memoria", proceso->pid);
    }

    t_paquete * paquete_recibido = recibir_paquete(socket_memoria);
    cerrar_conexion(socket_memoria);

    if (paquete_recibido->codigo_operacion != RESPUESTA_CREACION_PROCESO_EN_MEMORIA) {
        log_error(
            logger,
            "[KERNEL-MEMORIA] Se ha recibido un código de operación inválido [%d] en la respuesta de la solicitud para el pasaje del proceso [%d] a memoria principal",
            (int)paquete_recibido->codigo_operacion,
            proceso->pid);
        destruir_paquete(paquete_recibido);
        return false;
    }

    uint32_t pid = buffer_read_uint32(paquete_recibido->buffer);
    if (proceso->pid != pid) {
        log_error(
            logger,
            "[KERNEL-MEMORIA] El PID del proceso [%d] no coincide con el recibido de la memoria [%d]",
            proceso->pid,
            pid);
        // TODO: Revisar si deberiamos abortar ya que parece ser un error grave
        return false;
    }

    bool reserva_exisosa = buffer_read_uint8(paquete_recibido->buffer);

    destruir_paquete(paquete_recibido);
    return reserva_exisosa;
}

bool _comunicacion_con_memoria_para_rehidratar_proceso(pcb_t * proceso) {
    int socket_memoria = inicializar_conexion_memoria();

    t_buffer * buffer = buffer_create(sizeof(proceso->pid));
    buffer_add_uint32(buffer, proceso->pid);

    t_paquete * paquete = crear_paquete(SOLICITUD_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL, buffer);

    ssize_t bytes_enviados = enviar_paquete(socket_memoria, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        log_error(logger, "[KERNEL-MEMORIA] Error al solicitar el pasaje del proceso [%u] a memoria principal", proceso->pid);
        return false;
    }

    t_paquete * paquete_recibido = recibir_paquete(socket_memoria);
    cerrar_conexion(socket_memoria);

    if (paquete_recibido == NULL) {
        log_error(logger, "[KERNEL-MEMORIA] Error al recibir la respuesta de la memoria para el pasaje del proceso [%u] a memoria principal. Paquete nulo", proceso->pid);
        return false;
    }

    if (paquete_recibido->codigo_operacion != RESPUESTA_ENVIO_PROCESO_A_MEMORIA_PRINCIPAL) {
        log_error(
            logger,
            "[KERNEL-MEMORIA] Se ha recibido un código de operación inválido [%d] en la respuesta de la solicitud para el pasaje del proceso [%u] a memoria principal",
            (int)paquete_recibido->codigo_operacion,
            proceso->pid);
        destruir_paquete(paquete_recibido);
        return false;
    }

    uint32_t pid = buffer_read_uint32(paquete_recibido->buffer);
    if (proceso->pid != pid) {
        log_error(
            logger,
            "[KERNEL-MEMORIA] El PID del proceso [%d] no coincide con el recibido de la memoria [%d]",
            proceso->pid,
            pid);
        // TODO: Revisar si deberiamos abortar ya que parece ser un error grave
        return false;
    }

    bool reserva_exisosa = buffer_read_uint8(paquete_recibido->buffer);

    destruir_paquete(paquete_recibido);
    return reserva_exisosa;
}

void _ingresar_procesos_si_es_posible_fifo(t_queue * cola, pthread_mutex_t * lock, bool (*solicitud_a_memoria)(pcb_t *)) {
    mutex_lock_or_error(lock);
    pcb_t * proceso_aceptado = NULL;
    if (!queue_is_empty(cola)) {
        proceso_aceptado = queue_peek(cola);
    }

    if (proceso_aceptado != NULL && solicitud_a_memoria(proceso_aceptado)) {
        queue_pop(cola);
        mutex_unlock_or_error(lock);

        cambiar_estado_con_lock(proceso_aceptado, READY);
        planificador_corto_plazo.manejar_proceso_listo(proceso_aceptado);
        ejecutar_procesos_si_es_posible();

        _ingresar_procesos_si_es_posible_fifo(cola, lock, solicitud_a_memoria);
    } else {
        mutex_unlock_or_error(lock);
        ejecutar_procesos_si_es_posible();
    }
}

void _ingresar_procesos_si_es_posible_pmcp(t_list * lista, pthread_mutex_t * lock, bool (*solicitud_a_memoria)(pcb_t *)) {
    mutex_lock_or_error(lock);
    pcb_t * proceso_aceptado = NULL;
    if (!list_is_empty(lista)) {
        proceso_aceptado = list_get(lista, 0);
    }

    if (proceso_aceptado != NULL && solicitud_a_memoria(proceso_aceptado)) {
        list_remove(lista, 0);

        cambiar_estado_con_lock(proceso_aceptado, READY);
        mutex_unlock_or_error(lock);
        planificador_corto_plazo.manejar_proceso_listo(proceso_aceptado);

        _ingresar_procesos_si_es_posible_pmcp(lista, lock, solicitud_a_memoria);
    } else {
        mutex_unlock_or_error(lock);
    }
    ejecutar_procesos_si_es_posible();
}

/*
██╗      █████╗ ██████╗  ██████╗  ██████╗         ██████╗ ██╗      █████╗ ███████╗ ██████╗
██║     ██╔══██╗██╔══██╗██╔════╝ ██╔═══██╗        ██╔══██╗██║     ██╔══██╗╚══███╔╝██╔═══██╗
██║     ███████║██████╔╝██║  ███╗██║   ██║        ██████╔╝██║     ███████║  ███╔╝ ██║   ██║
██║     ██╔══██║██╔══██╗██║   ██║██║   ██║        ██╔═══╝ ██║     ██╔══██║ ███╔╝  ██║   ██║
███████╗██║  ██║██║  ██║╚██████╔╝╚██████╔╝        ██║     ███████╗██║  ██║███████╗╚██████╔╝
╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝  ╚═════╝         ╚═╝     ╚══════╝╚═╝  ╚═╝╚══════╝ ╚═════╝
*/

void _registrar_proceso_globalmente(pcb_t * proceso) {
    mutex_lock_or_error(&lock_lista_procesos);
    list_add(procesos, proceso);
    mutex_unlock_or_error(&lock_lista_procesos);

    mutex_lock_or_error(&lock_cantidad_procesos_pendientes);
    cantidad_procesos_pendientes++;
    mutex_unlock_or_error(&lock_cantidad_procesos_pendientes);
}

void _destruir_estructuras_proceso(pcb_t * proceso) {
    pthread_cond_destroy(&(proceso->cond_bloqueado));
    if (pthread_mutex_destroy(&(proceso->lock_estado)) < 0) {
        // El no poder hacer un post a un semáforo representa un error más allá de nuestro control. Decidimos abortar toda la ejecución.
        log_error_and_abort(logger, "[KERNEL-PROCESOS]: Se ha producido un error al intentar eliminar el lock del estado del proceso [PID: %u].  Error: %s", proceso->pid, strerror(errno));
    }
    if (pthread_mutex_destroy(&(proceso->lock_condicion_bloqueado)) < 0) {
        log_error_and_abort(logger, "[KERNEL-PROCESOS]: Se ha producido un error al intentar eliminar el lock de la condicion de bloqueado del proceso [PID: %u].  Error: %s", proceso->pid, strerror(errno));
    }
    if (pthread_mutex_destroy(&(proceso->lock_flag_desalojo)) < 0) {
        log_error_and_abort(logger, "[KERNEL-PROCESOS]: Se ha producido un error al intentar eliminar la flag de desalojo del proceso [PID: %u].  Error: %s", proceso->pid, strerror(errno));
    }
    sem_destroy(&(proceso->sem_hilo_suspension_iniciado));
    sem_destroy(&(proceso->sem_hilo_suspension_seteado));
    free(proceso->nombre_archivo_codigo_fuente);
    free(proceso);
}

bool _solicitar_a_memoria_destruccion_proceso(pcb_t * proceso) {
    int socket_memoria = inicializar_conexion_memoria();

    t_buffer * buffer = buffer_create(sizeof(proceso->pid));
    buffer_add_uint32(buffer, proceso->pid);

    t_paquete * paquete = crear_paquete(SOLICITUD_DESTRUCCION_PROCESO, buffer);

    ssize_t bytes_enviados = enviar_paquete(socket_memoria, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        log_error(logger, "[KERNEL-MEMORIA] Error al solicitar a la memoria la destrucción del proceso [%d]", proceso->pid);
        return false;
    }

    t_paquete * paquete_recibido = recibir_paquete(socket_memoria);
    cerrar_conexion(socket_memoria);

    if (paquete_recibido->codigo_operacion != RESPUESTA_DESTRUCCION_PROCESO) {
        log_error(
            logger,
            "[KERNEL-MEMORIA] Se ha recibido un código de operación inválido [%d] en la respuesta de la solicitud para la destruccion del proceso [%d]",
            (int)paquete_recibido->codigo_operacion,
            proceso->pid);
        destruir_paquete(paquete_recibido);
        return false;
    }

    uint32_t pid = buffer_read_uint32(paquete_recibido->buffer);
    if (proceso->pid != pid) {
        log_error(
            logger,
            "[KERNEL-MEMORIA] El PID del proceso [%d] no coincide con el recibido de la memoria [%d]",
            proceso->pid,
            pid);
        // TODO: Revisar si deberiamos abortar ya que parece ser un error grave
        return false;
    }

    bool destruccion_ok = buffer_read_uint8(paquete_recibido->buffer);

    destruir_paquete(paquete_recibido);
    return destruccion_ok;
}

void _manejar_finalizacion_proceso(pcb_t * proceso) {
    if (!_solicitar_a_memoria_destruccion_proceso(proceso)) {
        log_error(logger, "[KERNEL-PROCESOS] La memoria no ha podido destruir las estructuras asociadas al proceso %u", proceso->pid);
    }

    log_info(logger, "## (%u) - Finaliza el proceso", proceso->pid);
    log_info(
        logger,
        "## (%u) - Métricas de estado: NEW (%u) (%lu), READY (%u) (%lu), SUSP_READY (%u) (%lu), BLOCKED (%u) (%lu), SUSP_BLOCKED (%u) (%lu), EXEC (%u) (%lu), EXIT (%u) (%lu)",
        proceso->pid,
        proceso->me[0],
        proceso->mt[0],
        proceso->me[1],
        proceso->mt[1],
        proceso->me[2],
        proceso->mt[2],
        proceso->me[3],
        proceso->mt[3],
        proceso->me[4],
        proceso->mt[4],
        proceso->me[5],
        proceso->mt[5],
        proceso->me[6],
        proceso->mt[6]);

    mutex_lock_or_error(&lock_lista_procesos);
    if (list_remove_element(procesos, proceso)) {
        _destruir_estructuras_proceso(proceso);
    } else {
        log_warning(logger, "[KERNEL-PROCESOS] No se ha encontrado el proceso [PID: %d] que debia ser eliminado en la lista global de procesos", proceso->pid);
    }
    mutex_unlock_or_error(&lock_lista_procesos);

    pthread_mutex_lock(&lock_cantidad_procesos_pendientes);
    cantidad_procesos_pendientes--;
    if (cantidad_procesos_pendientes == 0) {
        log_trace(logger, "[KERNEL-PROCESOS] No hay más procesos pendientes. Se procedera con la finalización del sistema");
        sem_post_or_error(&hay_procesos_pendientes);
    }
    pthread_mutex_unlock(&lock_cantidad_procesos_pendientes);
}
/*
 _____ ___ _____ ___
|  ___|_ _|  ___/ _ \
| |_   | || |_ | | | |
|  _|  | ||  _|| |_| |
|_|   |___|_|   \___/
*/
// Planificador Largo Plazo: Inicializar estructuras - FIFO
void _plan_lp_ie_fifo() {
    procesos_nuevos = queue_create();
    if (pthread_mutex_init(&lock_procesos_nuevos, NULL) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el mutex_lock para la cola de procesos nuevos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Largo Plazo: Se inicializó la colección de procesos_nuevos como una cola");
}

void _plan_lp_ingresar_otro_proceso_si_es_posible_fifo() {
    _ingresar_procesos_si_es_posible_fifo(procesos_nuevos, &lock_procesos_nuevos, _comunicacion_con_memoria_para_creacion_proceso);
}

// Planificador Largo Plazo: Manejar Proceso Nuevo - FIFO
void _plan_lp_mpn_fifo(pcb_t * proceso) {
    mutex_lock_or_error(&lock_procesos_nuevos);
    queue_push(procesos_nuevos, proceso);
    mutex_unlock_or_error(&lock_procesos_nuevos);

    _registrar_proceso_globalmente(proceso);

    ingresar_procesos_si_es_posible();
    //_plan_lp_ingresar_otro_proceso_si_es_posible_fifo();
}

// Planificador Largo Plazo: Manejar Proceso Finalizado - FIFO
void _plan_lp_mpf_fifo(pcb_t * proceso) {
    _manejar_finalizacion_proceso(proceso);
    ingresar_procesos_si_es_posible();
    //_plan_lp_ingresar_otro_proceso_si_es_posible_fifo();
}

planificador_largo_plazo_t planificador_largo_plazo_fifo = {
    .inicializar_estructuras = _plan_lp_ie_fifo,
    .verificar_si_puede_ingresar_proceso_nuevo = _plan_lp_ingresar_otro_proceso_si_es_posible_fifo,
    .manejar_proceso_nuevo = _plan_lp_mpn_fifo,
    .manejar_proceso_finalizado = _plan_lp_mpf_fifo};

/*
 ____  __  __  ____ ____
|  _ \|  \/  |/ ___|  _ \
| |_) | |\/| | |   | |_) |
|  __/| |  | | |___|  __/
|_|   |_|  |_|\____|_|
*/

// Planificador Largo Plazo: Inicializar estructuras - PMCP
void _plan_lp_ie_pmcp() {
    procesos_nuevos = list_create();
    if (pthread_mutex_init(&lock_procesos_nuevos, NULL) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el mutex_lock para la lista de procesos nuevos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Largo Plazo: Se inicializó la colección de procesos_nuevos como una lista");
}

void _plan_lp_ingresar_otro_proceso_si_es_posible_pmcp() {
    _ingresar_procesos_si_es_posible_pmcp(procesos_nuevos, &lock_procesos_nuevos, _comunicacion_con_memoria_para_creacion_proceso);
}

bool _proceso_es_mas_chico(void * proceso1, void * proceso2) {
    return ((pcb_t *)proceso1)->espacio_memoria < ((pcb_t *)proceso2)->espacio_memoria;
}

// Planificador Largo Plazo: Manejar Proceso Nuevo - PMCP
void _plan_lp_mpn_pmcp(pcb_t * proceso) {
    mutex_lock_or_error(&lock_procesos_nuevos);
    list_add_sorted(procesos_nuevos, proceso, _proceso_es_mas_chico);
    mutex_unlock_or_error(&lock_procesos_nuevos);

    _registrar_proceso_globalmente(proceso);

    ingresar_procesos_si_es_posible();
    //_plan_lp_ingresar_otro_proceso_si_es_posible_pmcp();
}

// Planificador Largo Plazo: Manejar Proceso Finalizado - PMCP
void _plan_lp_mpf_pmcp(pcb_t * proceso) {
    _manejar_finalizacion_proceso(proceso);
    ingresar_procesos_si_es_posible();
    //_plan_lp_ingresar_otro_proceso_si_es_posible_pmcp();
}

planificador_largo_plazo_t planificador_largo_plazo_pmcp = {
    .inicializar_estructuras = _plan_lp_ie_pmcp,
    .verificar_si_puede_ingresar_proceso_nuevo = _plan_lp_ingresar_otro_proceso_si_es_posible_pmcp,
    .manejar_proceso_nuevo = _plan_lp_mpn_pmcp,
    .manejar_proceso_finalizado = _plan_lp_mpf_pmcp};

/*
███╗   ███╗███████╗██████╗ ██╗ █████╗ ███╗   ██╗ ██████╗         ██████╗ ██╗      █████╗ ███████╗ ██████╗
████╗ ████║██╔════╝██╔══██╗██║██╔══██╗████╗  ██║██╔═══██╗        ██╔══██╗██║     ██╔══██╗╚══███╔╝██╔═══██╗
██╔████╔██║█████╗  ██║  ██║██║███████║██╔██╗ ██║██║   ██║        ██████╔╝██║     ███████║  ███╔╝ ██║   ██║
██║╚██╔╝██║██╔══╝  ██║  ██║██║██╔══██║██║╚██╗██║██║   ██║        ██╔═══╝ ██║     ██╔══██║ ███╔╝  ██║   ██║
██║ ╚═╝ ██║███████╗██████╔╝██║██║  ██║██║ ╚████║╚██████╔╝        ██║     ███████╗██║  ██║███████╗╚██████╔╝
╚═╝     ╚═╝╚══════╝╚═════╝ ╚═╝╚═╝  ╚═╝╚═╝  ╚═══╝ ╚═════╝         ╚═╝     ╚══════╝╚═╝  ╚═╝╚══════╝ ╚═════╝
*/

bool _comunicacion_con_memoria_para_enviar_proceso_a_swap(pcb_t * proceso) {
    int socket_memoria = inicializar_conexion_memoria();

    t_buffer * buffer = buffer_create(sizeof(proceso->pid));
    buffer_add_uint32(buffer, proceso->pid);

    t_paquete * paquete = crear_paquete(SOLICITUD_ENVIO_PROCESO_A_SWAP, buffer);

    ssize_t bytes_enviados = enviar_paquete(socket_memoria, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        log_error(logger, "[KERNEL-MEMORIA] Error al solicitar el pasaje del proceso [%d] a swap", proceso->pid);
        return false;
    }

    t_paquete * paquete_recibido = recibir_paquete(socket_memoria);
    cerrar_conexion(socket_memoria);

    if (paquete_recibido->codigo_operacion != RESPUESTA_ENVIO_PROCESO_A_SWAP) {
        log_error(
            logger,
            "[KERNEL-MEMORIA] Se ha recibido un código de operación inválido [%d] en la respuesta de la solicitud para el pasaje del proceso [%d] a swap",
            (int)paquete_recibido->codigo_operacion,
            proceso->pid);
        destruir_paquete(paquete_recibido);
        return false;
    }

    uint32_t pid = buffer_read_uint32(paquete_recibido->buffer);
    if (proceso->pid != pid) {
        log_error(
            logger,
            "[KERNEL-MEMORIA] El PID del proceso [%d] no coincide con el recibido de la memoria [%d]",
            proceso->pid,
            pid);
        // TODO: Revisar si deberiamos abortar ya que parece ser un error grave
        return false;
    }

    bool operacion_exitosa = buffer_read_uint8(paquete_recibido->buffer);
    destruir_paquete(paquete_recibido);
    return operacion_exitosa;
}

void * _suspender_despues_de_un_tiempo(void * _pcb) {
    pcb_t * pcb = (pcb_t *)_pcb;
    uint32_t pid = pcb->pid;

    char * config_tiempo_suspension = "TIEMPO_SUSPENSION";
    if (!config_has_property(config, config_tiempo_suspension)) {
        log_error_and_abort(logger, "La configuración %s es requerida", config_tiempo_suspension);
    }
    int tiempo_suspension = config_get_int_value(config, config_tiempo_suspension);

    log_debug(logger, "[PROCESOS-PMP] Iniciando timer de %dms para suspender el proceso PID: %u", tiempo_suspension, pid);

    // TODO Ver si funciona bien el tema de la cond
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += tiempo_suspension / 1000;
    ts.tv_nsec += (tiempo_suspension % 1000) * 1000000;
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000L;
    }

    pthread_mutex_lock(&(pcb->lock_condicion_bloqueado));
    sem_post_or_error(&(pcb->sem_hilo_suspension_iniciado));
    while (!pcb->cancelar_suspension) {
        int res = pthread_cond_timedwait(&(pcb->cond_bloqueado), &(pcb->lock_condicion_bloqueado), &ts);
        if (res == ETIMEDOUT) {
            break; // timeout alcanzado
        }
    }

    if (pcb->cancelar_suspension) {
        pthread_mutex_unlock(&(pcb->lock_condicion_bloqueado));
        log_debug(logger, "[PROCESOS-PMP] Timer de suspension cancelado para PID %u", pid);
        return NULL;
    }
    pthread_mutex_unlock(&(pcb->lock_condicion_bloqueado));

    // usleep(tiempo_suspension * 1000);

    bool pcb_fue_suspendido = false;

    log_trace(logger, "[PROCESOS-PMP] Timer para suspender el PID %u finalizado. Verificando que el proceso aún se encuentre en el sistema...", pid);
    mutex_lock_or_error(&lock_lista_procesos);

    bool __es_el_proceso_buscado(void * __pcb) {
        return __pcb == pcb;
    }

    if (list_any_satisfy(procesos, __es_el_proceso_buscado)) {
        log_trace(logger, "[PROCESOS-PMP] El proceso PID %u aún se encuentra en el sistema. Verificando si aún se encuentra bloqueado...", pid);
        mutex_lock_or_error(&(pcb->lock_estado));
        if (pcb->estado == BLOCKED) {
            log_debug(logger, "[PROCESOS-PMP] El timer para suspender el PID %u finalizó y el proceso aún se encuentra bloqueado. Será suspendido.", pid);
            cambiar_estado(pcb, SUSP_BLOCKED);
            if (!_comunicacion_con_memoria_para_enviar_proceso_a_swap(pcb)) {
                log_error(logger, "[KERNEL-PROCESOS] La memoria no ha podido enviar el proceso a SWAP");
            }
            pcb_fue_suspendido = true;
        } else {
            log_debug(logger, "[PROCESOS-PMP] El timer para suspender el PID %u finalizó pero el proceso ya no se encuentra bloqueado por lo que no será modificado.", pid);
        }
        mutex_unlock_or_error(&(pcb->lock_estado));
    } else {
        log_debug(logger, "[PROCESOS-PMP] El timer para suspender el proceso con PID %u finalizó pero el proceso ya no se encuentra en el sistema por lo que no será suspendido", pid);
    }

    mutex_unlock_or_error(&lock_lista_procesos);

    if (pcb_fue_suspendido) {
        (planificador_mediano_plazo.manejar_proceso_suspendido_bloqueado)(pcb);
    }

    return NULL;
}
// Planificador Mediano Plazo: Manejar Proceso Bloqueado
void _plan_mp_mpb(pcb_t * pcb) {
    pthread_t hilo_conexion_inicial;
    pthread_create(&hilo_conexion_inicial, NULL, _suspender_despues_de_un_tiempo, pcb);
    pcb->hilo_suspension = hilo_conexion_inicial;
    sem_post_or_error(&(pcb->sem_hilo_suspension_seteado));
    // TODO: Revisar si el hilo debe o no ser joineado
    ejecutar_procesos_si_es_posible();
}

/*
 _____ ___ _____ ___
|  ___|_ _|  ___/ _ \
| |_   | || |_ | | | |
|  _|  | ||  _|| |_| |
|_|   |___|_|   \___/
*/

bool _plan_mp_hay_procesos_esperando_para_ingresar_fifo() {
    mutex_lock_or_error(&lock_procesos_susp_listos);
    bool is_empty_queue = queue_is_empty(procesos_susp_listos);
    mutex_unlock_or_error(&lock_procesos_susp_listos);
    return !is_empty_queue;
}

void _plan_mp_ie_fifo() {
    procesos_susp_listos = queue_create();
    if (pthread_mutex_init(&lock_procesos_susp_listos, NULL) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el mutex_lock para la cola de procesos suspendidos_listos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Mediano Plazo: Se inicializó la colección de procesos_suspendidos_listos como una cola");
}

void _plan_mp_reanudar_procesos_si_es_posible_fifo() {
    _ingresar_procesos_si_es_posible_fifo(procesos_susp_listos, &lock_procesos_susp_listos, _comunicacion_con_memoria_para_rehidratar_proceso);
}

// Planificador Mediano Plazo: Manejar Proceso Suspendido Bloqueado - FIFO
void _plan_mp_mpsb_fifo(pcb_t * proceso) {
    ingresar_procesos_si_es_posible();
}

// Planificador Mediano Plazo: Manejar Proceso Suspendido Listo - FIFO
void _plan_mp_mpsl_fifo(pcb_t * proceso) {
    mutex_lock_or_error(&lock_procesos_susp_listos);
    queue_push(procesos_susp_listos, proceso);
    mutex_unlock_or_error(&lock_procesos_susp_listos);

    ingresar_procesos_si_es_posible();
}

planificador_mediano_plazo_t planificador_mediano_plazo_fifo = {
    .inicializar_estructuras = _plan_mp_ie_fifo,
    .manejar_proceso_bloqueado = _plan_mp_mpb,
    .manejar_proceso_suspendido_bloqueado = _plan_mp_mpsb_fifo,
    .manejar_proceso_suspendido_listo = _plan_mp_mpsl_fifo,
    .hay_procesos_esperando_para_ingresar = _plan_mp_hay_procesos_esperando_para_ingresar_fifo,
    .verificar_si_puede_ingresar_proceso_susp_listo = _plan_mp_reanudar_procesos_si_es_posible_fifo};

/*
 ____  __  __  ____ ____
|  _ \|  \/  |/ ___|  _ \
| |_) | |\/| | |   | |_) |
|  __/| |  | | |___|  __/
|_|   |_|  |_|\____|_|
*/

bool _plan_mp_hay_procesos_esperando_para_ingresar_pmcp() {
    mutex_lock_or_error(&lock_procesos_susp_listos);
    bool is_empty_list = list_is_empty(procesos_susp_listos);
    mutex_unlock_or_error(&lock_procesos_susp_listos);
    return !is_empty_list;
}

void _plan_mp_ie_pmcp() {
    procesos_susp_listos = list_create();
    if (pthread_mutex_init(&lock_procesos_susp_listos, NULL) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el mutex_lock para la lista de procesos suspendidos_listos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Mediano Plazo: Se inicializó la colección de procesos_suspendidos_listos como una lista");
}

void _plan_mp_reanudar_procesos_si_es_posible_pmcp() {
    _ingresar_procesos_si_es_posible_pmcp(procesos_susp_listos, &lock_procesos_susp_listos, _comunicacion_con_memoria_para_rehidratar_proceso);
}

// Planificador Mediano Plazo: Manejar Proceso Suspendido Bloqueado - PMCP
void _plan_mp_mpsb_pmcp(pcb_t * proceso) {
    ingresar_procesos_si_es_posible();
}

// Planificador Mediano Plazo: Manejar Proceso Suspendido Listo - PMCP
void _plan_mp_mpsl_pmcp(pcb_t * proceso) {
    mutex_lock_or_error(&lock_procesos_susp_listos);
    list_add_sorted(procesos_susp_listos, proceso, _proceso_es_mas_chico);
    mutex_unlock_or_error(&lock_procesos_susp_listos);

    ingresar_procesos_si_es_posible();
}

planificador_mediano_plazo_t planificador_mediano_plazo_pmcp = {
    .inicializar_estructuras = _plan_mp_ie_pmcp,
    .manejar_proceso_bloqueado = _plan_mp_mpb,
    .manejar_proceso_suspendido_bloqueado = _plan_mp_mpsb_pmcp,
    .manejar_proceso_suspendido_listo = _plan_mp_mpsl_pmcp,
    .hay_procesos_esperando_para_ingresar = _plan_mp_hay_procesos_esperando_para_ingresar_pmcp,
    .verificar_si_puede_ingresar_proceso_susp_listo = _plan_mp_reanudar_procesos_si_es_posible_pmcp};

/*
 ██████╗ ██████╗ ██████╗ ████████╗ ██████╗         ██████╗ ██╗      █████╗ ███████╗ ██████╗
██╔════╝██╔═══██╗██╔══██╗╚══██╔══╝██╔═══██╗        ██╔══██╗██║     ██╔══██╗╚══███╔╝██╔═══██╗
██║     ██║   ██║██████╔╝   ██║   ██║   ██║        ██████╔╝██║     ███████║  ███╔╝ ██║   ██║
██║     ██║   ██║██╔══██╗   ██║   ██║   ██║        ██╔═══╝ ██║     ██╔══██║ ███╔╝  ██║   ██║
╚██████╗╚██████╔╝██║  ██║   ██║   ╚██████╔╝        ██║     ███████╗██║  ██║███████╗╚██████╔╝
 ╚═════╝ ╚═════╝ ╚═╝  ╚═╝   ╚═╝    ╚═════╝         ╚═╝     ╚══════╝╚═╝  ╚═╝╚══════╝ ╚═════╝
*/

// Planificador Corto Plazo: Inicializar estructuras - FIFO
void _plan_cp_ie_fifo() {
    procesos_listos = queue_create();
    if (pthread_mutex_init(&lock_procesos_listos, NULL) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el mutex_lock para la cola de procesos listos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Corto Plazo: Se inicializó la colección de procesos_listos como una cola");
}
// Planificador Corto Plazo: Manejar Proceso Listo - FIFO
void _plan_cp_mpl_fifo(pcb_t * proceso) {
    mutex_lock_or_error(&lock_procesos_listos);
    queue_push(procesos_listos, proceso);
    mutex_unlock_or_error(&lock_procesos_listos);

    ejecutar_procesos_si_es_posible();
}

bool _plan_cp_hay_procesos_esperando_ejecutar_fifo() {
    return !queue_is_empty(procesos_listos);
}

pcb_t * _plan_cp_obtener_siguiente_proceso_a_ejecutar_fifo() {
    pcb_t * siguiente_proceso = NULL;
    // TODO: Definir que vamos a querer hacer en caso de que se produzca un error con la CPU. Tal vez sea conveniente hacer un peek en vez de un pop
    if (_plan_cp_hay_procesos_esperando_ejecutar_fifo()) {
        siguiente_proceso = queue_pop(procesos_listos);
    }
    return siguiente_proceso;
}

planificador_corto_plazo_t planificador_corto_plazo_fifo = {
    .inicializar_estructuras = _plan_cp_ie_fifo,
    .manejar_proceso_listo = _plan_cp_mpl_fifo,
    .hay_procesos_esperando_ejecutar = _plan_cp_hay_procesos_esperando_ejecutar_fifo,
    .obtener_siguiente_proceso_a_ejecutar = _plan_cp_obtener_siguiente_proceso_a_ejecutar_fifo};

/*
 ____      _ _____
/ ___|    | |  ___|
\___ \ _  | | |_
 ___) | |_| |  _|
|____/ \___/|_|
*/

// Planificador Corto Plazo: Inicializar estructuras - SJF
void _plan_cp_ie_sjf() {
    procesos_listos = list_create();
    if (pthread_mutex_init(&lock_procesos_listos, NULL) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el mutex_lock para la lista de procesos listos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Corto Plazo: Se inicializó la colección de procesos_listos como una lista");
}

bool _tiene_menor_estimacion_actual(void * proceso_a, void * proceso_b) {
    return ((pcb_t *)proceso_a)->estimacion_actual < ((pcb_t *)proceso_b)->estimacion_actual;
}

void _calcular_nueva_estimacion(pcb_t * proceso) {
    if (proceso->tiempo_real_ejecutado_anterior == -1) {
        double estimacion_inicial = config_obtener_double_o_abortar("ESTIMACION_INICIAL");
        proceso->estimacion_actual = estimacion_inicial;
        proceso->tiempo_real_ejecutado_anterior = estimacion_inicial;
        log_trace(logger, "Planificador Corto Plazo: Se ha utilizado la estimacion inicial por defecto [%.5f] para el proceso [%d]", estimacion_inicial, proceso->pid);
    } else {
        double alpha = config_obtener_double_o_abortar("ALFA");
        // Actualizamos la estimación actual en función de la última ejecución
        proceso->estimacion_actual = alpha * proceso->tiempo_real_ejecutado_anterior + (1 - alpha) * proceso->estimacion_actual;
        log_debug(logger, "[PROCESOS] Se actualizo la estimacion del proceso PID %u. Estimacion actual: %.5f", proceso->pid, proceso->estimacion_actual);
    }
}

// Planificador Corto Plazo: Manejar Proceso Listo - SJF
void _plan_cp_mpl_sjf(pcb_t * proceso) {
    _calcular_nueva_estimacion(proceso);

    mutex_lock_or_error(&lock_procesos_listos);
    list_add_sorted(procesos_listos, proceso, _tiene_menor_estimacion_actual);
    mutex_unlock_or_error(&lock_procesos_listos);

    ejecutar_procesos_si_es_posible();
}

bool _plan_cp_hay_procesos_esperando_ejecutar_sjf() {
    return !list_is_empty(procesos_listos);
}

pcb_t * _plan_cp_obtener_siguiente_proceso_a_ejecutar_sjf() {
    pcb_t * siguiente_proceso = NULL;
    // TODO: Definir que vamos a querer hacer en caso de que se produzca un error con la CPU. Tal vez sea conveniente no eliminarlo
    if (_plan_cp_hay_procesos_esperando_ejecutar_sjf()) {
        siguiente_proceso = list_remove(procesos_listos, 0);
    }
    return siguiente_proceso;
}

planificador_corto_plazo_t planificador_corto_plazo_sjf = {
    .inicializar_estructuras = _plan_cp_ie_sjf,
    .manejar_proceso_listo = _plan_cp_mpl_sjf,
    .hay_procesos_esperando_ejecutar = _plan_cp_hay_procesos_esperando_ejecutar_sjf,
    .obtener_siguiente_proceso_a_ejecutar = _plan_cp_obtener_siguiente_proceso_a_ejecutar_sjf};

/*
 ____  ____ _____
/ ___||  _ \_   _|
\___ \| |_) || |
 ___) |  _ < | |
|____/|_| \_\|_|
*/

bool _esta_en_ejecucion(void * _proceso) {
    pcb_t * proceso = (pcb_t *)_proceso;
    mutex_lock_or_error(&(proceso->lock_estado));
    bool resultado = proceso->estado == EXEC;
    mutex_unlock_or_error(&(proceso->lock_estado));
    return resultado;
}

// Solo llamar para procesos que esten en READY
bool _tiene_menor_estimacion_restante(void * proceso_a, void * proceso_b) {
    return (((pcb_t *)proceso_a)->estimacion_actual - ((pcb_t *)proceso_a)->acumulador_tiempo_desalojo) < (((pcb_t *)proceso_b)->estimacion_actual - ((pcb_t *)proceso_b)->acumulador_tiempo_desalojo);
}

double _obtener_estimacion_restante(pcb_t * proceso, uint64_t tiempo_actual) {
    return proceso->estimacion_actual - proceso->acumulador_tiempo_desalojo - _obtener_tiempo_en_estado_actual(tiempo_actual, proceso->timestamp_inicio_estado_actual);
}

pcb_t * obtener_mayor_rafaga_restante() {
    uint64_t tiempo_actual = get_timestamp_ms();

    bool _le_queda_mas_tiempo(void * _proceso1, void * _proceso2) {
        return _obtener_estimacion_restante((pcb_t *)_proceso1, tiempo_actual) > _obtener_estimacion_restante((pcb_t *)_proceso2, tiempo_actual);
    }
    mutex_lock_or_error(&lock_lista_procesos);
    t_list * procesos_en_ejecucion = list_filter(procesos, _esta_en_ejecucion);
    mutex_unlock_or_error(&lock_lista_procesos);
    list_sort(procesos_en_ejecucion, _le_queda_mas_tiempo);
    pcb_t * proceso_con_mayor_rafaga_restante = list_get(procesos_en_ejecucion, 0);
    list_destroy(procesos_en_ejecucion);
    return proceso_con_mayor_rafaga_restante;
}

// Planificador Corto Plazo: Inicializar estructuras - SRT
void _plan_cp_ie_srt() {
    procesos_listos = list_create();
    if (pthread_mutex_init(&lock_procesos_listos, NULL) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el mutex_lock para la lista de procesos listos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Corto Plazo: Se inicializó la colección de procesos_listos como una lista");
}

void desalojar_proceso(pcb_t * proceso) {
    log_trace(logger, "[PROCESOS] Se ha solicitado el desalojo del proceso PID: %u", proceso->pid);
    t_buffer * buffer = buffer_create(sizeof(uint32_t));
    buffer_add_uint32(buffer, proceso->pid);
    t_paquete * paquete = crear_paquete(SOLICITUD_DESALOJO_PROCESO, buffer);
    ssize_t bytes_enviados = enviar_paquete(proceso->cpu->socket_interrupt, paquete, 0);
    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[KERNEL-PROCESOS] Se ha producido un error al enviar la solicitud de desalojo del proceso [%u] a la CPU", proceso->pid);
    }
    destruir_paquete(paquete);
    paquete = recibir_paquete(proceso->cpu->socket_interrupt);
    if (paquete->codigo_operacion != RESPUESTA_DESALOJO_PROCESO) {
        log_error_and_abort(logger, "[KERNEL-PROCESOS] Se ha recibido un codigo de operación inesperado en la respuesta del desalojo del proceso. OpCode recibido: %d", paquete->codigo_operacion);
    }
    uint32_t pid_recibido = buffer_read_uint32(paquete->buffer);
    uint8_t desalojo_ok = buffer_read_uint8(paquete->buffer);
    if (pid_recibido != proceso->pid) {
        log_error_and_abort(logger, "[KERNEL-PROCESOS] El pid recibido [%d] no coincide con el PID al que se le solicito el desalojo [%d]", pid_recibido, proceso->pid);
    }
    if (desalojo_ok != 1) {
        log_error_and_abort(logger, "[KERNEL-PROCESOS] Se ha producido un error al desalojar el proceso [%d]", proceso->pid);
    }
    log_info(logger, "## (%u) - Desalojado por algoritmo SJF/SRT", proceso->pid);
    destruir_paquete(paquete);
}

// Planificador Corto Plazo: Manejar Proceso Listo - SRT
void _plan_cp_mpl_srt(pcb_t * proceso) {
    bool viene_de_dealojo = false;
    mutex_lock_or_error(&(proceso->lock_flag_desalojo));
    if (!proceso->flag_desalojo) {
        mutex_unlock_or_error(&(proceso->lock_flag_desalojo));
        _calcular_nueva_estimacion(proceso);
    } else {
        proceso->flag_desalojo = false;
        mutex_unlock_or_error(&(proceso->lock_flag_desalojo));
        viene_de_dealojo = true;
        ejecutar_procesos_si_es_posible();
    }

    mutex_lock_or_error(&lock_procesos_listos);
    list_add_sorted(procesos_listos, proceso, _tiene_menor_estimacion_restante);
    // mutex_unlock_or_error(&lock_procesos_listos);
    // TODO: Revisar si sería correcto sacar el unlock y lock que están pegados
    // mutex_lock_or_error(&lock_procesos_listos);
    mutex_lock_or_error(&lock_cpus);

    log_debug(logger, "[PROCESOS] Ingreso nuevo proceso a READY (Viene de desalojo: %d) en SRT. PID %u. Estimacion restante:%.5f", viene_de_dealojo, proceso->pid, (proceso->estimacion_actual - proceso->acumulador_tiempo_desalojo));

    if (!viene_de_dealojo && hay_cpus_conectados() && !hay_cpus_libres()) {
        uint64_t tiempo_actual = get_timestamp_ms();
        pcb_t * proceso_mayor_rafaga_restante = obtener_mayor_rafaga_restante();
        double estimacion_restante_mayor = _obtener_estimacion_restante(proceso_mayor_rafaga_restante, tiempo_actual);
        if ((proceso->estimacion_actual - proceso->acumulador_tiempo_desalojo) < estimacion_restante_mayor) {
            log_debug(logger, "[PROCESOS] Se va a desalojar un proceso en SRT. PID %u. Estimacion restante:%.5f", proceso_mayor_rafaga_restante->pid, estimacion_restante_mayor);
            desalojar_proceso(proceso_mayor_rafaga_restante);
        }
    }
    mutex_unlock_or_error(&lock_procesos_listos);
    mutex_unlock_or_error(&lock_cpus);

    // Para que no se ejecute el mismo proceso si justo ahora tiene menos tiempo restante despues de ser desalojado, se ve si se puede ejecutar ANTES de meterlo en la lista de procesos listos
    if (!viene_de_dealojo) {
        ejecutar_procesos_si_es_posible();
    }
}

bool _plan_cp_hay_procesos_esperando_ejecutar_srt() {
    return !list_is_empty(procesos_listos);
}

pcb_t * _plan_cp_obtener_siguiente_proceso_a_ejecutar_srt() {
    pcb_t * siguiente_proceso = NULL;
    // TODO: Definir que vamos a querer hacer en caso de que se produzca un error con la CPU. Tal vez sea conveniente no eliminarlo
    if (_plan_cp_hay_procesos_esperando_ejecutar_srt()) {
        siguiente_proceso = list_remove(procesos_listos, 0);
    }
    return siguiente_proceso;
}

planificador_corto_plazo_t planificador_corto_plazo_srt = {
    .inicializar_estructuras = _plan_cp_ie_srt,
    .manejar_proceso_listo = _plan_cp_mpl_srt,
    .hay_procesos_esperando_ejecutar = _plan_cp_hay_procesos_esperando_ejecutar_srt,
    .obtener_siguiente_proceso_a_ejecutar = _plan_cp_obtener_siguiente_proceso_a_ejecutar_srt};
