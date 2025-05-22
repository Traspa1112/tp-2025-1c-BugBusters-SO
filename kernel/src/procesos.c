#include <procesos.h>

pthread_mutex_t lock_procesos_nuevos;
void * procesos_nuevos;

pthread_mutex_t lock_procesos_listos;
void * procesos_listos;

pthread_mutex_t lock_procesos_bloqueados;
void * procesos_bloqueados;
