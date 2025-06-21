#include <utils/timestamp.h>

// Devuelve el tienpo en formato "YYYY-MM-DDTHH:MM:SS"
char * obtener_timestamp() {
    time_t t = time(NULL);               // Obtener el tiempo actual
    struct tm * tm_info = localtime(&t); // Convertir a hora local

    char * timestamp = malloc(20 * sizeof(char)); // suficiente para "YYYY-MM-DDTHH:MM:SS\0"
    if (timestamp == NULL) {
        return NULL;
    }

    // Formatear el tiempo como cadena
    strftime(timestamp, 20, "%Y-%m-%dT%H:%M:%S", tm_info);

    return timestamp;
}