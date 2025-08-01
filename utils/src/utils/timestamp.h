#ifndef UTILS_TIMESTAMP_H_
#define UTILS_TIMESTAMP_H_
#include <stdlib.h>
#include <time.h>
#include <sys/time.h>
#include <string.h>
#include <utils/int.h>
#include <utils/logs.h>

char * obtener_timestamp();
uint64_t get_timestamp_ns();
uint64_t get_timestamp_ms();

#endif