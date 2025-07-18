#include <memoria_fisica.h>

int inicializar_conexion_memoria() {
    char * ip_memoria = config_obtener_string_o_abortar("IP_MEMORIA");
    char * puerto_memoria = config_obtener_string_o_abortar("PUERTO_MEMORIA");

    int socket = crear_conexion(ip_memoria, puerto_memoria);
    t_buffer * buffer = buffer_create(0);

    t_paquete * paquete = crear_paquete(CONEXION_CPU_MEMORIA, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "Error al enviar el handshake a la memoria");
    }

    log_trace(logger, "[MEMORIA-FISICA] Se ha iniciado el handshake con memoria, esperando respuesta...");
    paquete = recibir_paquete(socket);
    if (paquete->codigo_operacion != RESPUESTA_CONEXION_CPU_MEMORIA) {
        log_error_and_abort(logger, "[MEMORIA-FISICA] Error al realizar el handshake. Se esperaba %d, se recibió %d", RESPUESTA_CONEXION_CPU_MEMORIA, paquete->codigo_operacion);
    }
    destruir_paquete(paquete);
    log_trace(logger, "[MEMORIA-FISICA] Handshake con memoria completado!");

    return socket;
}

char * memoria_obtener_instruccion_y_argumentos(uint32_t pid, uint32_t pc) {
    int socket = inicializar_conexion_memoria();

    t_buffer * buffer = buffer_create(2 * sizeof(uint32_t)); // Se debe enviar el PID y el PC, ambos uint32_t
    buffer_add_uint32(buffer, pid);
    buffer_add_uint32(buffer, pc);

    t_paquete * paquete = crear_paquete(SOLICITUD_NUEVA_INSTRUCCION, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete, 0);
    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA-FISICA] Error al solicitar una nueva instrucción a la memoria. Error: %s", strerror(errno));
    }
    destruir_paquete(paquete);

    paquete = recibir_paquete(socket);

    if (paquete->codigo_operacion != RESPUESTA_NUEVA_INSTRUCCION) {
        log_error_and_abort(logger, "[MEMORIA-FISICA] Código de operación desconocido al recibir la nueva instrucción. Se esperaba %d, se recibió %d - PID=%d PC=%d.", RESPUESTA_NUEVA_INSTRUCCION, paquete->codigo_operacion, pid, pc);
    }

    char * instruccion_y_argumentos = buffer_read_string(paquete->buffer, NULL);

    destruir_paquete(paquete);
    close(socket);

    return instruccion_y_argumentos;
}

bool conexion_memoria_obtener_nro_marco(uint32_t pid, uint32_t * entradas_tabla_pagina, size_t cantidad_entradas, uint32_t * nro_marco) {
    int socket = inicializar_conexion_memoria();

    t_buffer * buffer = buffer_create(sizeof(uint32_t) * (1 + cantidad_entradas));
    buffer_add_uint32(buffer, pid);
    for (size_t nivel = 0; nivel < cantidad_entradas; nivel++) {
        buffer_add_uint32(buffer, entradas_tabla_pagina[nivel]);
    }

    t_paquete * paquete = crear_paquete(SOLICITUD_ACCESO_TABLA_PAGINAS, buffer);
    ssize_t enviados = enviar_paquete(socket, paquete, 0);
    if (enviados <= 0) {
        log_error(logger, "[MEMORIA-FISICA] Error al enviar la solicitud a la memoria para acceder a la tabla de páginas. Se informará al Kernel lo que podría resultar en la finalización del proceso. PID: %d", pid);
        close(socket);
        return false;
    }
    destruir_paquete(paquete);

    paquete = recibir_paquete(socket);
    if (paquete == NULL) {
        log_error(logger, "[MEMORIA-FISICA] Error al recibir la solicitud a la memoria para acceder a la tabla de páginas. Se informará al Kernel lo que podría resultar en la finalización del proceso. PID: %d", pid);
        close(socket);
        return false;
    }

    if (paquete->codigo_operacion != RESPUESTA_ACCESO_TABLA_PAGINAS) {
        log_error(logger, "[MEMORIA-FISICA] Se recibió un codigo de operación inesperado al acceder a la tabla de páginas en memoria. Se esperaba %d, se obtuvo %d. Se informará al Kernel lo que podría resultar en la finalización del proceso. PID: %d", RESPUESTA_ACCESO_TABLA_PAGINAS, paquete->codigo_operacion, pid);
        close(socket);
        return false;
    }

    uint32_t nro_marco_recibido = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    *nro_marco = nro_marco_recibido;
    close(socket);
    return true;
}

bool memoria_fisica_escribir(uint32_t pid, uint32_t nro_marco, uint32_t desplazamiento, char * data) {
    log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: %u:%u - Valor: %s", pid, nro_marco, desplazamiento, data);

    size_t tamanio_datos = strlen(data) + 1;

    if (desplazamiento >= tamanio_pagina) {
        log_error(logger, "[MEMORIA-FISICA] Desplazamiento inválido: PID %d - Direccion: %d:%d (escribiendo %ld bytes)", pid, nro_marco, desplazamiento, tamanio_datos);
        return false;
    }

    if (desplazamiento + tamanio_datos > tamanio_pagina) {
        log_error(logger, "[MEMORIA-FISICA] Se ha intentado escribir más datos de los que entran en una página. PID: %u, Dirección Física: %u:%u, Datos: %s", pid, nro_marco, desplazamiento, data);
        return false;
    }

    int socket = inicializar_conexion_memoria();

    t_buffer * buffer = buffer_create(sizeof(uint32_t) * 3 + buffer_calculate_string_size_on_buffer(data)); // PID, Frame, Offset, string_size, string
    buffer_add_uint32(buffer, pid);
    buffer_add_uint32(buffer, nro_marco);
    buffer_add_uint32(buffer, desplazamiento);
    buffer_add_string(buffer, data);

    t_paquete * paquete = crear_paquete(SOLICITUD_ESCRITURA_USUARIO, buffer);
    ssize_t enviados = enviar_paquete(socket, paquete, 0);

    destruir_paquete(paquete);
    if (enviados != tamanio_datos) {
        log_error(logger, "[MEMORIA-FISICA] Error al enviar solicitud de escritura de datos:  PID %d - Direccion: %d:%d (escribiendo %ld bytes)", pid, nro_marco, desplazamiento, tamanio_datos);
        close(socket);
        return false;
    }

    paquete = recibir_paquete(socket);
    if (paquete == NULL) {
        log_error(logger, "[MEMORIA-FISICA] Error al recibir la confirmacion de escritura. PID %d - Direccion: %d:%d (escribiendo %ld bytes)", pid, nro_marco, desplazamiento, tamanio_datos);
        close(socket);
        return false;
    }

    if (paquete->codigo_operacion != RESPUESTA_ESCRITURA_USUARIO) {
        log_error(logger, "[MEMORIA-FISICA] Código de operación desconocido. PID %d - Direccion: %d:%d (escribiendo %ld bytes)", pid, nro_marco, desplazamiento, tamanio_datos);
        close(socket);
        return false;
    }

    uint8_t operacion_exitosa = buffer_read_uint8(paquete->buffer);
    if (operacion_exitosa != 1) {
        log_error(logger, "[MEMORIA-FISICA] La memoria informó un error al realizar la operación de escritura. PID %d - Direccion: %d:%d (escribiendo %ld bytes)", pid, nro_marco, desplazamiento, tamanio_datos);
        close(socket);
        return false;
    }

    destruir_paquete(paquete);
    close(socket);
    return true;
}

bool memoria_fisica_escribir_marco(uint32_t pid, uint32_t nro_marco, char * data) {
    log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: %u:0 - Valor: %s", pid, nro_marco, data);
    size_t tamanio_datos = strlen(data) + 1;
    if (tamanio_datos > tamanio_pagina) {
        log_error(logger, "[MEMORIA-FISICA] Se ha intentado escribir más datos de los que entran en una página. PID: %u, Dirección Física: %u:0, Datos: %s", pid, nro_marco, data);
        return false;
    }

    t_buffer * buffer = buffer_create(sizeof(uint32_t) * 2 + buffer_calculate_string_size_on_buffer(data)); // PID, Frame, Tamaño + strlen(datos) +1
    buffer_add_uint32(buffer, pid);
    buffer_add_uint32(buffer, nro_marco);
    buffer_add_string(buffer, data);

    int socket = inicializar_conexion_memoria();

    t_paquete * paquete = crear_paquete(SOLICITUD_ESCRITURA_PAGINA_COMPLETA, buffer);
    ssize_t enviados = enviar_paquete(socket, paquete, 0);
    destruir_paquete(paquete);

    if (enviados <= 0) {
        log_error(logger, "[MEMORIA-FISICA] Error al enviar solicitud de escritura de datos:  PID %d - Direccion: %d:%d (escribiendo %ld bytes)", pid, nro_marco, 0, tamanio_datos);
        close(socket);
        return false;
    }

    paquete = recibir_paquete(socket);
    if (paquete == NULL) {
        log_error(logger, "[MEMORIA-FISICA] Error al recibir la confirmacion de escritura. PID %d - Direccion: %d:%d (escribiendo %ld bytes)", pid, nro_marco, 0, tamanio_datos);
        close(socket);
        return false;
    }

    if (paquete->codigo_operacion != RESPUESTA_ESCRITURA_PAGINA_COMPLETA) {
        log_error(logger, "[MEMORIA-FISICA] Código de operación desconocido. PID %d - Direccion: %d:%d (escribiendo %ld bytes)", pid, nro_marco, 0, tamanio_datos);
        close(socket);
        return false;
    }

    uint8_t operacion_exitosa = buffer_read_uint8(paquete->buffer);
    if (operacion_exitosa != 1) {
        log_error(logger, "[MEMORIA-FISICA] Error al recibir la confirmacion de escritura. PID %d - Direccion: %d:%d (escribiendo %ld bytes)", pid, nro_marco, 0, tamanio_datos);
        close(socket);
        return false;
    }

    destruir_paquete(paquete);
    close(socket);
    return true;
}

bool memoria_fisica_leer(uint32_t pid, uint32_t nro_marco, uint32_t desplazamiento, size_t tamanio, char * data) {
    log_info(logger, "PID: %u - Acción: LEER - Dirección Física: %u:%u - Valor: %s", pid, nro_marco, desplazamiento, data);

    if (desplazamiento + tamanio > tamanio_pagina) {
        log_error(logger, "[MEMORIA-FISICA] Se ha intentado leer más datos de los contenidos en un frame. PID: %u, Dirección: %u:%u. Cantidad datos: %u", pid, nro_marco, desplazamiento, tamanio);
        return false;
    }

    // Agus: Me quedé acá!

    t_buffer * buffer = buffer_create(sizeof(uint32_t) * 4); // PID, Frame, Offset, Tamaño a escribir
    buffer_add_uint32(buffer, pid);
    buffer_add_uint32(buffer, nro_marco);
    buffer_add_uint32(buffer, desplazamiento);
    buffer_add_uint32(buffer, (uint32_t)tamanio);

    t_paquete * paquete = crear_paquete(SOLICITUD_LECTURA_USUARIO, buffer);
    ssize_t enviados = enviar_paquete(fd_memoria, paquete, 0);
    /* destruir_paquete(1) ya destruye el buffer internamente */
    destruir_paquete(paquete);
    paquete = NULL;
    buffer = NULL;
    if (enviados <= 0) {
        log_error_and_abort(logger, "Error al enviar solicitud de lectura de datos:  PID %d - Direccion: %d:%d (leyendo %ld bytes)", pid, nro_marco, desplazamiento, tamanio);
    }

    paquete = recibir_paquete(fd_memoria);
    if (paquete == NULL) {
        log_error_and_abort(logger, "Error al recibir la confirmacion de lectura. PID %d - Direccion: %d:%d (leyendo %ld bytes)", pid, nro_marco, desplazamiento, tamanio);
    }

    if (paquete->codigo_operacion != RESPUESTA_LECTURA_USUARIO) {
        log_error_and_abort(logger, "Código de operación desconocido. PID %d - Direccion: %d:%d (leyendo %ld bytes)", pid, nro_marco, desplazamiento, tamanio);
    }

    size_t tamanio_leido;
    char * marco_contenido = buffer_read_string(paquete->buffer, (uint32_t *)&tamanio_leido);
    if (data != NULL) {
        strncpy(data, marco_contenido, tamanio_leido);
    }

    destruir_paquete(paquete);

    return tamanio_leido;
}

size_t memoria_fisica_leer_marco(uint32_t pid, uint32_t nro_marco, char * data) {
    log_info(logger, "PID: %u - Acción: LEER - Dirección Física: %u:0 - Valor: %s", pid, nro_marco, data);
    t_buffer * buffer = buffer_create(sizeof(uint32_t) * 2); // PID, Frame
    buffer_add_uint32(buffer, pid);
    buffer_add_uint32(buffer, nro_marco);

    t_paquete * paquete = crear_paquete(SOLICITUD_LECTURA_PAGINA_COMPLETA, buffer);
    ssize_t enviados = enviar_paquete(fd_memoria, paquete, 0);
    /* destruir_paquete(1) ya destruye el buffer internamente */
    destruir_paquete(paquete);
    paquete = NULL;
    buffer = NULL;
    if (enviados <= 0) {
        log_error_and_abort(logger, "Error al enviar solicitud de lectura de datos:  PID %d - Direccion: %d:%d (leyendo %ld bytes)", pid, nro_marco, 0, tamanio_pagina);
    }

    paquete = recibir_paquete(fd_memoria);
    if (paquete == NULL) {
        log_error_and_abort(logger, "Error al recibir la confirmacion de lectura. PID %d - Direccion: %d:%d (leyendo %ld bytes)", pid, nro_marco, 0, tamanio_pagina);
    }

    if (paquete->codigo_operacion != RESPUESTA_LECTURA_PAGINA_COMPLETA) {
        log_error_and_abort(logger, "Código de operación desconocido. PID %d - Direccion: %d:%d (leyendo %ld bytes)", pid, nro_marco, 0, tamanio_pagina);
    }

    size_t tamanio_leido;
    char * marco_contenido = buffer_read_string(paquete->buffer, (uint32_t *)&tamanio_leido);
    if (data != NULL) {
        strncpy(data, marco_contenido, tamanio_leido);
    }

    destruir_paquete(paquete);

    return tamanio_leido;
}

void inicializar_memoria_fisica() {
    int socket_memoria = inicializar_conexion_memoria();

    t_buffer * buffer = buffer_create(0);

    t_paquete * paquete = crear_paquete(SOLICITUD_DATOS_MEMORIA, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket_memoria, paquete, 0);
    destruir_paquete(paquete);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[CPU-MEMORIA] Error al solicitar los datos de la memoria");
    }

    paquete = recibir_paquete(socket_memoria);
    if (paquete == NULL) {
        log_error_and_abort(logger, "[CPU-MEMORIA] Error al recibi los datos de la memoria");
    }

    if (paquete->codigo_operacion != RESPUESTA_DATOS_MEMORIA) {
        log_error_and_abort(logger, "[CPU-MEMORIA] Código de operación desconocido. Se esperaba %d. Se obtuvo %d", RESPUESTA_DATOS_MEMORIA, paquete->codigo_operacion);
    }

    uint32_t _cantidad_niveles = buffer_read_uint32(paquete->buffer);
    uint32_t _tamanio_marco = buffer_read_uint32(paquete->buffer);
    uint32_t _entradas_por_tabla = buffer_read_uint32(paquete->buffer);

    inicializar_mmu(_cantidad_niveles, _tamanio_marco, _entradas_por_tabla);
    destruir_paquete(paquete);
}
