#include <cpu.h>

void * manejar_cpu(void * client_socket_fd_ptr) {
    int socket = *((int *)client_socket_fd_ptr);
    free(client_socket_fd_ptr);

    t_paquete * paquete = recibir_paquete(socket);
    // Cada operacion tiene que destruir el paquete luego de utilizarlo
    switch (paquete->codigo_operacion) {
    case SOLICITUD_NUEVA_INSTRUCCION: {
        obtener_instruccion(socket, paquete);
        break;
    }
    case SOLICITUD_ACCESO_TABLA_PAGINAS: {
        acceso_tabla_paginas(socket, paquete);
        break;
    }
    case SOLICITUD_ESCRITURA_USUARIO: {
        escritura_usuario(socket, paquete);
        break;
    }
    case SOLICITUD_LECTURA_USUARIO: {
        lectura_usuario(socket, paquete);
        break;
    }
    case SOLICITUD_LECTURA_PAGINA_COMPLETA: {
        lectura_pagina_completa(socket, paquete);
        break;
    }
    case SOLICITUD_ESCRITURA_PAGINA_COMPLETA: {
        escritura_pagina_completa(socket, paquete);
        break;
    }
    case SOLICITUD_DATOS_MEMORIA: {
        handshake_cpu(socket, paquete);
        break;
    }
    default: {
        log_error_and_abort(logger, "[MEMORIA] - Codigo de operacion desconocido %u", paquete->codigo_operacion);
    }
    }

    close(socket);
    return NULL;
}

void obtener_instruccion(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t pc = buffer_read_uint32(paquete->buffer);

    destruir_paquete(paquete);

    char * instruccion = recuperar_instruccion(pid, pc); // NO LIBERAR MEMORIA, se hace despues en la destruccion del proceso

    t_buffer * buffer = buffer_create(buffer_calculate_string_size_on_buffer(instruccion));

    buffer_add_string(buffer, instruccion);

    log_info(logger, "## PID: %u - Obtener instrucción: %u - Instrucción: %s", pid, pc, instruccion);

    t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_NUEVA_INSTRUCCION, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete_respuesta, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al enviar respuesta a la cpu para obtener instruccion");
        return;
    }

    destruir_paquete(paquete_respuesta);
}

void acceso_tabla_paginas(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t entradas_tablas[memconfig.cantidad_niveles];
    for (uint32_t i = 0; i < memconfig.cantidad_niveles; i++) {
        entradas_tablas[i] = buffer_read_uint32(paquete->buffer);
        if (entradas_tablas[i] > memconfig.entradas_por_tabla) {
            log_error_and_abort(logger, "[MEMORIA] - Se intento acceder a una entrada de tabla que no existe %u", entradas_tablas[i]);
            return;
        }
    }
    destruir_paquete(paquete);

    uint32_t frame = recuperar_frame(pid, entradas_tablas);
    if (frame == UINT32_MAX) {
        log_error_and_abort(logger, "[MEMORIA] - Ocurrio un error al recuperar el frame");
        return;
    }

    t_buffer * buffer = buffer_create(sizeof(frame));

    buffer_add_uint32(buffer, frame);

    log_trace(logger, "## PID: %u - Lectura de tabla de paginas", pid);

    t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_ACCESO_TABLA_PAGINAS, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete_respuesta, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al enviar respuesta a la cpu para acceder a tabla de paginas");
        return;
    }

    destruir_paquete(paquete_respuesta);
}

void escritura_usuario(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t frame = buffer_read_uint32(paquete->buffer);
    uint32_t offset = buffer_read_uint32(paquete->buffer);
    uint32_t longitud;
    char * data = buffer_read_string(paquete->buffer, &longitud);
    log_trace(logger, "Se quiere escribir %.*s", longitud, data);

    escritura_memoria_usuario(pid, frame, offset, data, longitud);

    t_buffer * buffer = buffer_create(sizeof(uint8_t));

    buffer_add_uint8(buffer, (uint8_t)1);

    t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_ESCRITURA_USUARIO, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete_respuesta, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al enviar respuesta a la cpu para escribir en espacio de usuario");
        return;
    }

    log_info(logger, "## PID: %u - Escritura - Dir. Física: %u %u - Tamaño: %u", pid, frame, offset, longitud);

    free(data);
    destruir_paquete(paquete_respuesta);
}

void lectura_usuario(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t frame = buffer_read_uint32(paquete->buffer);
    uint32_t offset = buffer_read_uint32(paquete->buffer);
    uint32_t longitud = buffer_read_uint32(paquete->buffer);

    void * lectura = lectura_memoria_usuario(pid, frame, offset, longitud);

    t_buffer * buffer = buffer_create(longitud + sizeof(uint32_t));

    buffer_add_uint32(buffer, longitud);
    buffer_add(buffer, lectura, longitud);

    t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_LECTURA_USUARIO, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete_respuesta, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al enviar respuesta a la cpu para leer espacio de usuario");
        return;
    }

    log_info(logger, "## PID: %u - Lectura - Dir. Física: %u %u - Tamaño: %u", pid, frame, offset, longitud);

    free(lectura);
    destruir_paquete(paquete_respuesta);
}

void lectura_pagina_completa(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t frame = buffer_read_uint32(paquete->buffer);

    void * lectura = lectura_memoria_usuario(pid, frame, 0, memconfig.tamanio_pagina);

    t_buffer * buffer = buffer_create(memconfig.tamanio_pagina + sizeof(uint32_t));

    buffer_add_uint32(buffer, memconfig.tamanio_pagina);
    buffer_add(buffer, lectura, memconfig.tamanio_pagina);

    t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_LECTURA_PAGINA_COMPLETA, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete_respuesta, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al enviar respuesta a la cpu para leer pagina completa");
        return;
    }

    log_info(logger, "## PID: %u - Lectura - Dir. Física: %u %u - Tamaño: %d", pid, frame, 0U, memconfig.tamanio_pagina);

    free(lectura);
    destruir_paquete(paquete_respuesta);
}

void escritura_pagina_completa(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t frame = buffer_read_uint32(paquete->buffer);
    uint32_t longitud;
    char * data = buffer_read_string(paquete->buffer, &longitud);
    if (longitud != memconfig.tamanio_pagina) {
        log_error_and_abort(logger, "[MEMORIA] - La longitud del contenido a escribir no es igual al tamanio de la pagina");
        return;
    }
    log_trace(logger, "Se quiere escribir %.*s", longitud, data);

    escritura_memoria_usuario(pid, frame, (uint32_t)0U, data, longitud);

    t_buffer * buffer = buffer_create(sizeof(uint8_t));

    buffer_add_uint8(buffer, (uint8_t)1U);

    t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_ESCRITURA_PAGINA_COMPLETA, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete_respuesta, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al enviar respuesta a la cpu para escribir pagina completa");
        return;
    }

    log_info(logger, "## PID: %u - Escritura - Dir. Física: %u %u - Tamaño: %d", pid, frame, 0U, memconfig.tamanio_pagina);

    free(data);
    destruir_paquete(paquete_respuesta);
}

void handshake_cpu(int socket, t_paquete * paquete) {
    t_buffer * buffer = buffer_create(sizeof(memconfig.cantidad_niveles) + sizeof(memconfig.tamanio_pagina) + sizeof(memconfig.entradas_por_tabla));
    buffer_add_uint32(buffer, memconfig.cantidad_niveles);
    buffer_add_uint32(buffer, memconfig.tamanio_pagina);
    buffer_add_uint32(buffer, memconfig.entradas_por_tabla);

    t_paquete * paquete_respuesta = crear_paquete(RESPUESTA_DATOS_MEMORIA, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete_respuesta, 0);

    destruir_paquete(paquete_respuesta);
    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA] - Error al enviar respuesta al cpu");
        return;
    }

    destruir_paquete(paquete);
}