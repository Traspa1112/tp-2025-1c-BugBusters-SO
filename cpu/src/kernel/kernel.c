#include <kernel/kernel.h>

sem_t sem_interrupcion_esperando_ser_atendida;
pthread_mutex_t lock_flag_interrupcion_pendiente;
bool interrupcion_pendiente = false;

sem_t sem_ejecucion_finalizada;

int socket_despachos = -1;
int socket_interrupciones = -1;
int pid_actual = -1;

void inicializar_semaforos_kernel() {
    sem_init_or_error(&sem_interrupcion_esperando_ser_atendida, 0, 0);
    mutex_init_or_error(&lock_flag_interrupcion_pendiente);
    sem_init_or_error(&sem_ejecucion_finalizada, 0, 0);
}