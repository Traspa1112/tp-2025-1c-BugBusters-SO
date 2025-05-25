#ifndef __CPU_KERNEL_DISPATCH_H
#define __CPU_KERNEL_DISPATCH_H
#include <pthread.h>

/**
 * Inicializa y crea el hilo de dispatch.
 * 
 * @param   id_cpu      ID de la CPU. 
 * @param   ip          Dirección IP del kernel.
 * @param   puerto      Puerto del distach del kernel.
 * 
 * @return  Referencia al hilo del cliente de dispatch.
 * @throw   SIGABRT
 */
pthread_t crear_hilo_cliente_dispatch(char* id_cpu, char* ip, char* puerto);


#endif // #ifndef _CPU_KERNEL_DISPATCH_H