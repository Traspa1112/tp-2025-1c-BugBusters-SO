#include <conversor.h>

char * int_a_cadena(int numero) {
    char * cadena = malloc(11 * sizeof(char)); // 11 es suficiente para int de 32 bits sin signo
    if (cadena == NULL)
        return NULL;

    snprintf(cadena, 11, "%d", numero);
    return cadena;
}