#ifndef UTILS_ARCHIVOS_H

#define UTILS_ARCHIVOS_H

#include <commons/txt.h>
#include <sys/stat.h>
#include <utils/logs.h>

bool existe_directorio(char *path);
void crear_directorio_si_no_existe(char *path);
bool existe_archivo(char *path);
void crear_archivo_si_no_existe(char *path);

#endif