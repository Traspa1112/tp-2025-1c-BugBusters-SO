#ifndef UTILS_CONFIG_H
#define UTILS_CONFIG_H
#include <utils/logs.h>
#include <utils/init.h>

char * config_obtener_o_abortar_string(char * key);
int config_obtener_o_abortar_int(char * key);
double config_obtener_o_abortar_double(char * key);
#endif