#include <kernel.h>
#include <utils/buffer.h>
#include <utils/comunicaciones.h>

void inicializar_cliente_dispatch(char * id_cpu);
void inicializar_cliente_interrupt(char * id_cpu);
void espero_finalizacion_kernel();