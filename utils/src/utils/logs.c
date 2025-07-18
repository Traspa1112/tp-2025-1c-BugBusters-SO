#include <utils/logs.h>

t_log * logger;

void log_error_and_abort(t_log * logger, const char * message_template, ...) {
    va_list arguments;
    va_start(arguments, message_template);
    log_error(logger, message_template, arguments);
    va_end(arguments); // TODO: Revisar si debería quedar al final a pesar de no tener sentido por el abort.
    abort();
}