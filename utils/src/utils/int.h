#ifndef UTILS_INT_H_
#define UTILS_INT_H_
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

char * int_a_cadena(int numero);
uint32_t round_up_division(uint32_t dividendo, uint32_t divisor);
bool uint32_mult_overflow(uint32_t a, uint32_t b, uint32_t * resultado);
uint32_t uint_pow(uint32_t base, uint32_t exp);

#endif