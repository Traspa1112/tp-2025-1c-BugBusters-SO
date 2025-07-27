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

// Hace la potenciacion de una base diferente de 0, si hay overflow devuelve UINT32_MAX
uint32_t uint_pow(uint32_t base, uint32_t exp) {
    uint32_t resultado = 1;

    while (true)
    {
        if (exp & 1){
            if(uint32_mult_overflow(resultado, base, &resultado)){
                return UINT32_MAX;
            }
        }
        exp >>= 1;
        if(exp == 0){
            break;
        }
        if(uint32_mult_overflow(base, base, &base)){
            return UINT32_MAX;
        }
    }
    return resultado;
}

// Hace una multiplicacion, retorna true si hubo overflow
bool uint32_mult_overflow(uint32_t a, uint32_t b, uint32_t * resultado) {
    // Convertimos a unsigned long long (uint64_t) para usar el builtin
    unsigned long long temp_result;

    // Uso builtin para saber si hay overflow con 64 bits
    if (__builtin_umulll_overflow((unsigned long long)a, (unsigned long long)b, &temp_result)) {
        return true;
    }

    // Verificamos si el resultado cabe en un uint32_t
    if (temp_result > UINT32_MAX) {
        return true;
    }

    // Si todo esta bien, se castea el resultado
    *resultado = (uint32_t)temp_result;
    return false;
}