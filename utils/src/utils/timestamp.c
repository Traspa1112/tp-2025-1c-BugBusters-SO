#include <utils/timestamp.h>

// Devuelve el tienpo en formato "YYYY-MM-DDTHH:MM:SS"
char * obtener_timestamp() {
    struct timeval te; 
    gettimeofday(&te, NULL);
    time_t t = time(NULL);               // Obtener el tiempo actual
    struct tm * tm_info = localtime(&t); // Convertir a hora local

    char * timestamp = malloc(27 * sizeof(char)); // suficiente para "YYYY-MM-DDTHH:MM:SS,mmmmmm\0"
    if (timestamp == NULL) {
        return NULL;
    }

    // Formatear el tiempo como cadena
    strftime(timestamp, 20, "%Y-%m-%dT%H:%M:%S", tm_info);
    strncat(timestamp, ",", 2);
    strncat(timestamp, int_a_cadena(te.tv_usec % 1000000), 6); //Le agrego los microsegundos

    return timestamp;
}