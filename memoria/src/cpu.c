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
        log_error_and_abort(logger, "[MEMORIA-CPU] - Codigo de operacion desconocido %d", paquete->codigo_operacion);
    }
    }

    cerrar_conexion(socket);
    return NULL;
}

void obtener_instruccion(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t pc = buffer_read_uint32(paquete->buffer);

    destruir_paquete(paquete);

    char * instruccion;
    uint8_t codigo_exito = recuperar_instruccion(pid, pc, &instruccion);

    t_buffer * buffer = buffer_create(buffer_calculate_string_size_on_buffer(instruccion) + sizeof(codigo_exito));

    buffer_add_uint8(buffer, codigo_exito);
    buffer_add_string(buffer, instruccion);

    enviar_paquete_confirmacion_cpu(socket, buffer, RESPUESTA_NUEVA_INSTRUCCION);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_info(logger, "## PID: %u - Obtener instrucción: %u - Instrucción: %s", pid, pc, instruccion);
    } else {
        log_debug(logger, "## PID: %u - No se pudo obtener la instrucción: %u ", pid, pc);
    }

    free(instruccion);
}

void acceso_tabla_paginas(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t entradas_tablas[memconfig.cantidad_niveles];

    bool exito_leer_buffer = true;

    for (uint32_t i = 0; i < memconfig.cantidad_niveles; i++) {
        entradas_tablas[i] = buffer_read_uint32(paquete->buffer);
        if (entradas_tablas[i] > memconfig.entradas_por_tabla) {
            log_error(logger, "[MEMORIA-CPU] - Se intento acceder a una entrada de tabla que no existe. PID %u. Tabla %u", pid, entradas_tablas[i]);
            exito_leer_buffer = false;
            break;
        }
        log_debug(logger, "## PID: %u - Se recibio posicion de tabla %u. Posicion: %u", pid, (i + 1), entradas_tablas[i]);
    }
    destruir_paquete(paquete);

    uint8_t codigo_exito;
    uint32_t frame;
    if (exito_leer_buffer) {
        codigo_exito = recuperar_frame(pid, entradas_tablas, &frame);
    } else {
        codigo_exito = MEMORY_FAILURE;
    }

    t_buffer * buffer = buffer_create(sizeof(frame) + sizeof(codigo_exito));

    buffer_add_uint8(buffer, codigo_exito);
    buffer_add_uint32(buffer, frame);

    enviar_paquete_confirmacion_cpu(socket, buffer, RESPUESTA_ACCESO_TABLA_PAGINAS);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_debug(logger, "## PID: %u - Lectura de tabla de paginas. Frame: %u", pid, frame);
    } else {
        log_debug(logger, "## PID: %u - No se pudo leer la tabla de paginas", pid);
    }
}

void escritura_usuario(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t frame = buffer_read_uint32(paquete->buffer);
    uint32_t offset = buffer_read_uint32(paquete->buffer);
    uint32_t longitud;
    char * data = buffer_read_string(paquete->buffer, &longitud);
    destruir_paquete(paquete);

    log_debug(logger, "[MEMORIA-CPU] - Se quiere escribir en espacio de memoria. PID: %u. Frame: %u. Offset: %u. Contenido: %.*s", pid, frame, offset, longitud, data);

    uint8_t codigo_exito = escritura_memoria_usuario(pid, frame, offset, data, longitud);

    t_buffer * buffer = buffer_create(sizeof(codigo_exito));

    buffer_add_uint8(buffer, codigo_exito);

    enviar_paquete_confirmacion_cpu(socket, buffer, RESPUESTA_ESCRITURA_USUARIO);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_info(logger, "## PID: %u - Escritura - Dir. Física: %u %u - Tamaño: %u", pid, frame, offset, longitud);
    } else {
        log_debug(logger, "## PID: %u - No se pudo hacer la escritura en espacio de memoria - Dir. Física: %u %u - Tamaño: %u", pid, frame, offset, longitud);
    }

    free(data);
}

void escritura_pagina_completa(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t frame = buffer_read_uint32(paquete->buffer);
    uint32_t longitud;
    char * data = buffer_read_string(paquete->buffer, &longitud);
    destruir_paquete(paquete);

    bool data_valida = true;
    if (longitud != memconfig.tamanio_pagina) {
        log_error(logger, "[MEMORIA-CPU] - La longitud del contenido a escribir no es igual al tamanio de la pagina");
        data_valida = false;
    }

    uint8_t codigo_exito;
    if (data_valida) {
        log_debug(logger, "[MEMORIA-CPU] - Se quiere escribir pagina completa en espacio de memoria. PID: %u. Frame: %u. Contenido: %.*s", pid, frame, longitud, data);

        codigo_exito = escritura_memoria_usuario(pid, frame, (uint32_t)0U, data, longitud);
    } else {
        codigo_exito = MEMORY_FAILURE;
    }

    t_buffer * buffer = buffer_create(sizeof(codigo_exito));

    buffer_add_uint8(buffer, codigo_exito);

    enviar_paquete_confirmacion_cpu(socket, buffer, RESPUESTA_ESCRITURA_PAGINA_COMPLETA);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_info(logger, "## PID: %u - Escritura - Dir. Física: %u %u - Tamaño: %u", pid, frame, 0U, longitud);
    } else {
        log_debug(logger, "## PID: %u - No se pudo hacer la escritura en espacio de memoria - Dir. Física: %u %u - Tamaño: %u", pid, frame, 0U, longitud);
    }

    free(data);
}

void lectura_usuario(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t frame = buffer_read_uint32(paquete->buffer);
    uint32_t offset = buffer_read_uint32(paquete->buffer);
    uint32_t longitud = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    void * lectura = malloc(longitud);
    if (lectura == NULL) {
        log_error_and_abort(logger, "[MEMORIA-CPU] - No se pudo reservar memoria para la lectura del espacio de memoria. PID: %u. Frame: %u. Offset: %u. Longitud: %u", pid, frame, offset, longitud);
    }
    uint8_t codigo_exito = lectura_memoria_usuario(pid, frame, offset, longitud, &lectura);

    t_buffer * buffer = buffer_create(sizeof(longitud) + longitud + sizeof(codigo_exito));

    buffer_add_uint8(buffer, codigo_exito);
    buffer_add_uint32(buffer, longitud);
    buffer_add(buffer, lectura, longitud);

    enviar_paquete_confirmacion_cpu(socket, buffer, RESPUESTA_LECTURA_USUARIO);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_debug(logger, "[MEMORIA-CPU] - Se leyo del espacio de memoria. PID: %u. Frame: %u. Offset: %u. Contenido: %.*s", pid, frame, offset, longitud, (char *)lectura);
        log_info(logger, "## PID: %u - Lectura - Dir. Física: %u %u - Tamaño: %u", pid, frame, offset, longitud);
    } else {
        log_info(logger, "## PID: %u - No se pude realizar la lectura - Dir. Física: %u %u - Tamaño: %u", pid, frame, offset, longitud);
    }

    free(lectura);
}

void lectura_pagina_completa(int socket, t_paquete * paquete) {
    uint32_t pid = buffer_read_uint32(paquete->buffer);
    uint32_t frame = buffer_read_uint32(paquete->buffer);
    destruir_paquete(paquete);

    void * lectura = malloc(memconfig.tamanio_pagina);
    if (lectura == NULL) {
        log_error_and_abort(logger, "[MEMORIA-CPU] - No se pudo reservar memoria para la lectura de una pagina completa. PID: %u. Frame: %u. Offset: %u", pid, frame, 0U);
    }
    uint8_t codigo_exito = lectura_memoria_usuario(pid, frame, 0, memconfig.tamanio_pagina, &lectura);

    t_buffer * buffer = buffer_create(sizeof(uint32_t) + memconfig.tamanio_pagina + sizeof(codigo_exito));

    buffer_add_uint8(buffer, codigo_exito);
    buffer_add_uint32(buffer, (uint32_t)memconfig.tamanio_pagina);
    buffer_add(buffer, lectura, (uint32_t)memconfig.tamanio_pagina);

    enviar_paquete_confirmacion_cpu(socket, buffer, RESPUESTA_LECTURA_PAGINA_COMPLETA);

    if (codigo_exito == MEMORY_SUCCESS) {
        log_debug(logger, "[MEMORIA-CPU] - Se leyo del espacio de memoria. PID: %u. Frame: %u. Contenido: %.*s", pid, frame, memconfig.tamanio_pagina, (char *)lectura);
        log_info(logger, "## PID: %u - Lectura - Dir. Física: %u %u - Tamaño: %u", pid, frame, 0U, memconfig.tamanio_pagina);
    } else {
        log_info(logger, "## PID: %u - No se pude realizar la lectura - Dir. Física: %u %u - Tamaño: %u", pid, frame, 0U, memconfig.tamanio_pagina);
    }

    free(lectura);
}

void handshake_cpu(int socket, t_paquete * paquete) {
    destruir_paquete(paquete);
    t_buffer * buffer = buffer_create((sizeof(uint32_t) * 3U) + sizeof(uint8_t));
    buffer_add_uint32(buffer, memconfig.cantidad_niveles);
    buffer_add_uint32(buffer, memconfig.tamanio_pagina);
    buffer_add_uint32(buffer, memconfig.entradas_por_tabla);
    buffer_add_uint8(buffer, MEMORY_SUCCESS);

    enviar_paquete_confirmacion_cpu(socket, buffer, RESPUESTA_DATOS_MEMORIA);

    log_debug(logger, "[MEMORIA-CPU] - Conexion inicial establecida con cpu");
}

void enviar_paquete_confirmacion_cpu(int socket, t_buffer * buffer, enum codigo_operacion codigo) {
    t_paquete * paquete = crear_paquete(codigo, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, paquete, 0);

    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[MEMORIA-CPU] - Error al enviar respuesta al cpu. OpCode: %d", codigo);
    }

    destruir_paquete(paquete);
}