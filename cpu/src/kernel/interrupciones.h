#ifndef __CPU_KERNEL_INTERRUPCIONES_H
#define __CPU_KERNEL_INTERRUPCIONES_H
#include <pthread.h>

/**
 * Inicializa el hilo de escucha de interrupciones, dados la IP y el puerto del kernel.
 * 
 * @param   ip      String conteniendo la dirección IP del kernel.
 * @param   puerto  String conteniendo el puerto del kernel.
 * 
 * @returns Referencia al hilo de interrupciones
 * @throws  SIGABRT
 */
pthread_t crear_hilo_interrupciones(char* ip, char* puerto);


#endif // #ifndef __CPU_KERNEL_INTERRUPCIONES_H