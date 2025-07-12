#include <utils/int.h>

// Convierte un int a char *. Recordar liberar el char* luego de usarlo
char * int_a_cadena(int numero) {
    char * cadena = malloc(11 * sizeof(char)); // 11 es suficiente para int de 32 bits sin signo
    if (cadena == NULL)
        return NULL;

    snprintf(cadena, 11, "%d", numero);
    return cadena;
}

// Division redondeando para arriba de numeros enteros positivos
uint32_t round_up_division(uint32_t dividendo, uint32_t divisor) {
    return ((dividendo + (divisor - (uint32_t)1U)) / divisor);
}