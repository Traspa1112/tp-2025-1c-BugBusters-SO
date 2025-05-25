#ifndef __CPU_MEMORIA_MEMORIA_H
#define __CPU_MEMORIA_MEMORIA_H
#include <stdbool.h>
#include <utils/comunicaciones.h>

bool memoria_obtener_instruccion(int pc, t_paquete** instruccion);

void inicializar_memoria(const char* ip, const char* puerto);

#endif //#ifndef __CPU_MEMORIA_H