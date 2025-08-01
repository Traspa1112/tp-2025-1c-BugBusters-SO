#include <utils/timestamp.h>

// Devuelve el tienpo en formato "YYYY-MM-DDTHH:MM:SS"
char * obtener_timestamp() {
    struct timeval te; 
    gettimeofday(&te, NULL);
    time_t t = time(NULL);               // Obtener el tiempo actual
    if (t == ((time_t)-1)) {
        return NULL;
    }
    struct tm * tm_info = localtime(&t); // Convertir a hora local

    char * timestamp = malloc(27 * sizeof(char)); // suficiente para "YYYY-MM-DDTHH:MM:SS,mmmmmm\0"
    if (timestamp == NULL) {
        return NULL;
    }
    char * aux = int_a_cadena(te.tv_usec % 1000000);
    // Formatear el tiempo como cadena
    strftime(timestamp, 20, "%Y-%m-%dT%H:%M:%S", tm_info);
    strncat(timestamp, ",", 2);
    strncat(timestamp, aux, 6); //Le agrego los microsegundos
    free(aux);
    return timestamp;
}

uint64_t get_timestamp_ns() {
    struct timespec ts;
    if(clock_gettime(CLOCK_MONOTONIC, &ts) != 0){
        log_error_and_abort(logger, "Fallo la obtencion de la timestamp en nanosegundos");
    }
    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}

uint64_t get_timestamp_ms() {
    return get_timestamp_ns() / 1000000ULL;
}