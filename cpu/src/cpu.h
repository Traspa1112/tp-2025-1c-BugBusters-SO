#ifndef __CPU_H
#define __CPU_H
#include <stdbool.h>
#include <commons/config.h>
#include <commons/log.h>

/**
 * @brief   Determina si un identificador de CPU es válido.
*/
bool es_identificador_valido(int id_cpu);

/*
 * @brief       Comienza el procesamiento de la CPU.
 * 
 * @param   id      Identificador de la CPU. 
 * @param   config  Configuración de la CPU.
 * @param   logger  Logger.
 * 
*/
int correr_cpu(int id, const t_config* config, const t_log* logger);

#endif