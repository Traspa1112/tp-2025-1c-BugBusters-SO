#ifndef UTILS_LOGS_H_
#define UTILS_LOGS_H_
#include <commons/log.h>
#include <stdarg.h>
#include <stdlib.h>

extern t_log * logger;
void log_error_and_abort(t_log * logger, const char * message, ...);
#endif