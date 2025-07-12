#ifndef MEMORIA_CONFIGURACION_H_

#define MEMORIA_CONFIGURACION_H_

#include <memoria.h>
#include <utils/archivos.h>
#include <utils/init.h>

bool verificar_configuracion(char * key);
bool es_puerto_valido(int port);
void inicializar_configuracion();

#endif