#ifndef __CPU_KERNEL_DISPATCH_H
#define __CPU_KERNEL_DISPATCH_H

/**
 * Inicializa y crea el cliente de dispatch.
 * 
 * @param   id_cpu      ID de la CPU. 
 * @param   ip          Dirección IP del kernel.
 * @param   puerto      Puerto del distach del kernel.
 * 
 * @return  Referencia al hilo del cliente de dispatch.
 * @throw   SIGABRT
 */
void inicializar_cliente_dispatch(char* id_cpu, char* ip, char* puerto);


#endif // #ifndef _CPU_KERNEL_DISPATCH_H