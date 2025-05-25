#include <procesos.h>

pthread_mutex_t lock_procesos_nuevos;
void * procesos_nuevos;

pthread_mutex_t lock_procesos_listos;
void * procesos_listos;

pthread_mutex_t lock_procesos_bloqueados;
void * procesos_bloqueados;

/**** PLANIFICADORES LARGO PLAZO ****/

// Planificador Largo Plazo: Manejar Proceso Nuevo - FIFO
void _plan_lp_mpn_fifo(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Suspendido Bloqueado - FIFO
void _plan_lp_mpsb_fifo(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Suspendido Listo - FIFO
void _plan_lp_mpsl_fifo(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Finalizado - FIFO
void _plan_lp_mpf_fifo(pcb_t * proceso);

planificador_largo_plazo_t planificador_largo_plazo_fifo = {
    .manejar_proceso_nuevo = _plan_lp_mpn_fifo,
    .manejar_proceso_suspendido_bloqueado = _plan_lp_mpsb_fifo,
    .manejar_proceso_suspendido_listo = _plan_lp_mpsl_fifo,
    .manejar_proceso_finalizado = _plan_lp_mpf_fifo};

// Planificador Largo Plazo: Manejar Proceso Nuevo - SJF
void _plan_lp_mpn_sjf(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Suspendido Bloqueado - SJF
void _plan_lp_mpsb_sjf(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Suspendido Listo - SJF
void _plan_lp_mpsl_sjf(pcb_t * proceso);
// Planificador Largo Plazo: Manejar Proceso Finalizado - SJF
void _plan_lp_mpf_sjf(pcb_t * proceso);

planificador_largo_plazo_t planificador_largo_plazo_sjf = {
    .manejar_proceso_nuevo = _plan_lp_mpn_sjf,
    .manejar_proceso_suspendido_bloqueado = _plan_lp_mpsb_sjf,
    .manejar_proceso_suspendido_listo = _plan_lp_mpsl_sjf,
    .manejar_proceso_finalizado = _plan_lp_mpf_sjf};

/**** PLANIFICADORES MEDIANO PLAZO ****/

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
        // Avisarle a memoria que tiene que pasar el proceso a SWAP
        (planificador_largo_plazo.manejar_proceso_suspendido_bloqueado)(pcb);
    } else {
        pthread_mutex_unlock(&(pcb->lock_estado));
    }
}

void * _manejar_proceso_bloqueado(pcb_t * pcb) {
    pthread_t hilo_conexion_inicial;
    pthread_create(&hilo_conexion_inicial, NULL, _supsender_despues_de_un_tiempo, pcb);
    // TODO: Revisar si el hilo debe o no ser joineado
}

planificador_mediano_plazo_t planificador_mediano_plazo_utn = {
    .manejar_proceso_bloqueado = _manejar_proceso_bloqueado};