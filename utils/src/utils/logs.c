#include <utils/logs.h>

t_log * logger;

void log_error_and_abort(t_log * logger, const char * message_template, ...) {
    char formatted_message[1024];

    va_list arguments;
    va_start(arguments, message_template);
    vsnprintf(formatted_message, sizeof(formatted_message), message_template, arguments);
    va_end(arguments);

    log_error(logger, "%s", formatted_message);
    abort();
}