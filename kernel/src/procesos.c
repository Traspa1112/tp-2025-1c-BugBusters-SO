#include <procesos.h>

// TODO: Buscar un mejor lugar para inicializarla. De momento es responsabilidad del planificador de largo plazo
pthread_mutex_t lock_lista_proceos;
t_list * procesos;

pthread_mutex_t lock_procesos_nuevos;
void * procesos_nuevos;

pthread_mutex_t lock_procesos_listos;
void * procesos_listos;

pthread_mutex_t lock_procesos_susp_listos;
void * procesos_susp_listos;

int nivel_multiprogramacion_actual() {
    // Un proceso está en memoria si está en READY, RUNNING o BLOQUEADO
    bool _esta_en_memoria(void * _pcb) {
        pcb_t * pcb = (pcb_t *)_pcb;
        return pcb->estado == READY || pcb->estado == RUNNING || pcb->estado == BLOCKED;
    }
    // El nivel de multiprogramación está dado por la cantidad de procesos en memoria
    pthread_mutex_lock(&lock_lista_proceos);
    int nivel_multiprogramacion = list_count_satisfying(procesos, _esta_en_memoria);
    pthread_mutex_unlock(&lock_lista_proceos);
    return nivel_multiprogramacion;
}

int grado_multiprogramacion() {
    char * config_grado_multiprogramacion = "GRADO_MULTIPROGRAMACION";
    if (!config_has_property(config, config_grado_multiprogramacion)) {
        log_error_and_abort(logger, "La configuracion %s es requerida", config_grado_multiprogramacion);
    }
    return config_get_int_value(config, config_grado_multiprogramacion);
}

/**** PLANIFICADORES LARGO PLAZO ****/

// Planificador Largo Plazo: Inicializar estructuras - FIFO
void _plan_lp_ie_fifo() {
    procesos_nuevos = queue_create();
    if (pthread_mutex_init(&lock_procesos_nuevos, NULL) == -1) {
        log_error_and_abort(logger, "Se producido un error al inicializar el mutex_lock para la cola de procesos nuevos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Largo Plazo: Se inicializó la colección de procesos_nuevos como una cola");

    procesos_susp_listos = queue_create();
    if (pthread_mutex_init(&lock_procesos_susp_listos, NULL) == -1) {
        log_error_and_abort(logger, "Se producido un error al inicializar el mutex_lock para la cola de procesos suspendidos_listos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Largo Plazo: Se inicializó la colección de procesos_suspendidos_listos como una cola");

    procesos = list_create();
    if (pthread_mutex_init(&lock_lista_proceos, NULL) == -1) {
        log_error_and_abort(logger, "Se producido un error al inicializar el mutex_lock para la lista de procesos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Largo Plazo: Se inicializó la colección general de procesos como una lista");
}

void __plan_lp_inicializar_primer_proceso_si_es_posible_fifo(t_queue * cola, pthread_mutex_t * lock) {
    if (nivel_multiprogramacion_actual() < grado_multiprogramacion()) {
        pthread_mutex_lock(lock);
        pcb_t * proceso_aceptado = NULL;
        if (!queue_is_empty(cola)) {
            proceso_aceptado = queue_pop(cola);
        }
        pthread_mutex_unlock(&lock);

        if (proceso_aceptado != NULL) {
            pthread_mutex_lock(&(proceso_aceptado->lock_estado));
            proceso_aceptado->estado = READY;
            pthread_mutex_unlock(&(proceso_aceptado->lock_estado));

            // TODO: Comunicarse con la memoria para pedir que el proceso sea creado/reestablecido

            __plan_lp_inicializar_primer_proceso_si_es_posible_fifo(cola, lock);
        }
    }
}

void _plan_lp_verificar_si_puede_ingresar_otro_proceso_fifo() {
    __plan_lp_inicializar_primer_proceso_si_es_posible_fifo(procesos_susp_listos, &lock_procesos_susp_listos);

    // Sólo deben ingresar procesos desde NEW si no quedan procesos en SUSP_BLOCKED
    if (queue_is_empty(procesos_susp_listos)) {
        __plan_lp_inicializar_primer_proceso_si_es_posible_fifo(procesos_nuevos, &lock_procesos_nuevos);
    }
}

// Planificador Largo Plazo: Manejar Proceso Nuevo - FIFO
void _plan_lp_mpn_fifo(pcb_t * proceso) {
    pthread_mutex_lock(&lock_procesos_nuevos);
    queue_push(procesos_nuevos, proceso);
    pthread_mutex_unlock(&lock_procesos_nuevos);

    pthread_mutex_lock(&lock_lista_proceos);
    list_add(procesos, proceso);
    pthread_mutex_unlock(&lock_lista_proceos);

    _plan_lp_verificar_si_puede_ingresar_otro_proceso_fifo();
}

// Planificador Largo Plazo: Manejar Proceso Finalizado - FIFO
void _plan_lp_mpf_fifo(pcb_t * proceso) {
    _plan_lp_verificar_si_puede_ingresar_otro_proceso_fifo();
    // TODO: Ver que hacer con el PCB una vez finalizado
}

// Planificador Largo Plazo: Manejar Proceso Suspendido Bloqueado - UTN
void _plan_lp_mpsb_fifo(pcb_t * proceso) {
    _plan_lp_verificar_si_puede_ingresar_otro_proceso_fifo();
}

// Planificador Largo Plazo: Manejar Proceso Suspendido Listo - UTN
void _plan_lp_mpsl_fifo(pcb_t * proceso) {
    pthread_mutex_lock(&lock_procesos_susp_listos);
    queue_push(procesos_susp_listos, proceso);
    pthread_mutex_unlock(&lock_procesos_susp_listos);

    _plan_lp_verificar_si_puede_ingresar_otro_proceso_fifo();
}

planificador_largo_plazo_t planificador_largo_plazo_fifo = {
    .inicializar_estructuras = _plan_lp_ie_fifo,
    .verificar_si_puede_ingresar_proceso_nuevo = _plan_lp_verificar_si_puede_ingresar_otro_proceso_fifo,
    .manejar_proceso_nuevo = _plan_lp_mpn_fifo,
    .manejar_proceso_finalizado = _plan_lp_mpf_fifo,
    .manejar_proceso_suspendido_bloqueado = _plan_lp_mpsb_fifo,
    .manejar_proceso_suspendido_listo = _plan_lp_mpsl_fifo};

// Planificador Largo Plazo: Manejar Proceso Nuevo - PMCP
void _plan_lp_mpn_pmcp(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Finalizado - PMCP
void _plan_lp_mpf_pmcp(pcb_t * proceso);

planificador_largo_plazo_t planificador_largo_plazo_pmcp = {
    .manejar_proceso_nuevo = _plan_lp_mpn_pmcp,
    .manejar_proceso_finalizado = _plan_lp_mpf_pmcp};

/**** PLANIFICADORES MEDIANO PLAZO ****/

void _plan_mp_ie_utn() {
    /*
        Debido a que el control de la colección de procesos_susendidos_listos fue cedida al planificador de largo plazo,
        el planificador de corto plazo ya no maneja estructuras pero mantenemos la función
        por compatibilidad con posibles nuevos algoritmos.
    */
}

void _supsender_despues_de_un_tiempo(void * _pcb) {
    pcb_t * pcb = (pcb_t *)_pcb;

    char * config_tiempo_suspension = "TIEMPO_SUSPENSION";
    if (!config_has_property(config, config_tiempo_suspension)) {
        log_error_and_abort(logger, "La configuración %s es requerida", config_tiempo_suspension);
    }
    int tiempo_suspension = config_get_int_value(config, config_tiempo_suspension);

    // Esperamos el tiempo configurado y luego reevaluamos el estado del proceso. Si sigue bloqueado, lo suspendemos
    sleep(tiempo_suspension);

    pthread_mutex_lock(&(pcb->lock_estado));
    if (pcb->estado == BLOCKED) {
        pcb->estado = SUSP_BLOCKED;
        pthread_mutex_unlock(&(pcb->lock_estado));
        // TODO: Avisarle a memoria que tiene que pasar el proceso a SWAP
        (planificador_largo_plazo.manejar_proceso_suspendido_bloqueado)(pcb);
    } else {
        pthread_mutex_unlock(&(pcb->lock_estado));
    }
}

// Planificador Mediano Plazo: Manejar Proceso Bloqueado - UTN
void _plan_mp_mpb_utn(pcb_t * pcb) {
    pthread_t hilo_conexion_inicial;
    pthread_create(&hilo_conexion_inicial, NULL, _supsender_despues_de_un_tiempo, pcb);
    // TODO: Revisar si el hilo debe o no ser joineado
}

planificador_mediano_plazo_t planificador_mediano_plazo_utn = {
    .inicializar_estructuras = _plan_mp_ie_utn,
    .manejar_proceso_bloqueado = _plan_mp_mpb_utn,
};

/**** PLANIFICADORES CORTO PLAZO ****/

// Planificador Corto Plazo: Inicializar estructuras - FIFO
void _plan_cp_ie_fifo() {
    void * procesos_listos = queue_create();
    if (pthread_mutex_init(&lock_procesos_listos, NULL) == -1) {
        log_error_and_abort(logger, "Se producido un error al inicializar el mutex_lock para la cola de procesos listos. Error: %s", strerror(errno));
    }
    log_trace(logger, "Planificador Corto Plazo: Se inicializó la colección de procesos_listos como una cola");
}
// Planificador Corto Plazo: Manejar Proceso Listo - FIFO
void _plan_cp_mpl_fifo(pcb_t * proceso) {
    // TODO: Implementar: Debe verificar si existen CPUs disponibles
}

planificador_corto_plazo_t planificador_corto_plazo_fifo = {
    .inicializar_estructuras = _plan_cp_ie_fifo,
    .manejar_proceso_listo = _plan_cp_mpl_fifo};