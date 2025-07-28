#include <memoria.h>

bool escribir_en_memoria(uint32_t pid, uint32_t direccion_logica, char * datos) {
    uint32_t nro_pagina = obtener_numero_de_pagina(direccion_logica);
    uint32_t desplazamiento = obtener_desplazamiento(direccion_logica);

    char * datos_restantes = datos;

    if (string_length(datos_restantes) + desplazamiento > tamanio_pagina) {
        // Primero escribimos los datos faltantes para completar una página y luego las sucesivas páginas
        if (!escribir_en_cache_o_memoria_real(pid, nro_pagina, desplazamiento, datos_restantes, tamanio_pagina - desplazamiento)) {
            // No hay que hacer free(datos_restantes) ya que apunta al mismo lugar que datos y datos todavía es válida
            return false;
        }

        datos_restantes += tamanio_pagina - desplazamiento;
    }

    while (string_length(datos_restantes) > tamanio_pagina) {
        if (!escribir_pagina_completa_en_cache_o_memoria_real(pid, nro_pagina, datos_restantes)) {
            // No hay que hacer free(datos_restantes) ya que apunta al mismo lugar que datos y datos todavía es válida
            return false;
        }
        datos_restantes += tamanio_pagina;
    }
    if (string_length(datos_restantes) > 0) {
        // No hay que hacer free(datos_restantes) ya que apunta al mismo lugar que datos y datos todavía es válida
        return escribir_en_cache_o_memoria_real(pid, nro_pagina, desplazamiento, datos_restantes, string_length(datos_restantes));
    }
    return true;
}

char * leer_de_memoria(uint32_t pid, uint32_t direccion_logica, uint32_t longitud) {
    char * datos_leidos = calloc(1, longitud + 1);
    if (datos_leidos == NULL) {
        return NULL;
    }
    uint32_t nro_pagina = obtener_numero_de_pagina(direccion_logica);
    uint32_t desplazamiento = obtener_desplazamiento(direccion_logica);

    uint32_t cant_datos_leidos = 0;
    if (desplazamiento + longitud > tamanio_pagina) {
        char * buffer = leer_de_cache_o_memoria_real(pid, nro_pagina, desplazamiento, tamanio_pagina - desplazamiento);
        if (buffer == NULL) {
            free(datos_leidos);
            return NULL;
        }
        // Appendeamos el bloque de datos obtenido al total de datos_leidos
        memcpy(datos_leidos + cant_datos_leidos, buffer, tamanio_pagina - desplazamiento);
        free(buffer);
        cant_datos_leidos += tamanio_pagina - desplazamiento;
    }
    while (longitud - cant_datos_leidos > tamanio_pagina) {
        char * buffer = leer_pagina_completa_de_cache_o_memoria_real(pid, nro_pagina);
        if (buffer == NULL) {
            free(datos_leidos);
            return NULL;
        }
        // Appendeamos el bloque de datos obtenido al total de datos_leidos
        memcpy(datos_leidos + cant_datos_leidos, buffer, tamanio_pagina);
        free(buffer);
        cant_datos_leidos += tamanio_pagina;
    }
    if (longitud - cant_datos_leidos > 0) {
        char * buffer = leer_de_cache_o_memoria_real(pid, nro_pagina, desplazamiento, longitud - cant_datos_leidos);
        if (buffer == NULL) {
            free(datos_leidos);
            return NULL;
        }
        // Appendeamos el bloque de datos obtenido al total de datos_leidos
        memcpy(datos_leidos + cant_datos_leidos, buffer, longitud - cant_datos_leidos);

        free(buffer);
    }
    return datos_leidos;
}