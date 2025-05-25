#include <procesos.h>

pthread_mutex_t lock_procesos_nuevos;
void * procesos_nuevos;

pthread_mutex_t lock_procesos_listos;
void * procesos_listos;

pthread_mutex_t lock_procesos_bloqueados;
void * procesos_bloqueados;

void * manejar_proceso_bloqueado(pcb_t * pcb) {
    int tiempo_suspension = config_get_int_value(config, "TIEMPO_SUSPENSION");
    sleep(tiempo_suspension);
    if (pcb->estado == BLOCKED) {
        pthread_mutex_lock(pcb->lock_estado);
        pcb->estado = SUSP_BLOCKED;
        pthread_mutex_unlock(pcb->lock_estado);
        // Avisarle a memoria que tiene que pasar el proceso a SWAP
        // Verificar si más procesos pueden entrar ya que liberamos la RAM al mandar a este proceso a SWAP
    }
}