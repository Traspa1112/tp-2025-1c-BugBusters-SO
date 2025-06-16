#ifndef UTILS_CONFIG_H
#define UTILS_CONFIG_H
#include <utils/logs.h>
#include <utils/init.h>

char * config_obtener_string_o_abortar(char * key);
int config_obtener_int_o_abortar(char * key);
double config_obtener_double_o_abortar(char * key);
#endif