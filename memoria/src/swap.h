#ifndef MEMORIA_SWAP_H_

#define MEMORIA_SWAP_H_

#include <memoria.h>

void inicializar_swap();
void finalizar_swap();
uint8_t recuperar_proceso_de_swap(uint32_t pid_original);
uint8_t enviar_proceso_a_swap(uint32_t pid_original);
void llevar_a_swap(void * _, uint32_t * pagina);
void traer_de_swap(void * _, uint32_t * pagina);
void liberar_proceso_swap(t_proceso * proceso);
uint8_t reservar_swap(uint32_t paginas);
void disponibilizar_swap(uint32_t paginas);
uint32_t asignar_bitmap_swap();
void liberar_bitmap_swap(uint32_t i);
void espero_retardo_swap();

#endif