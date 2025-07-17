#include <inicializaciones.h>

void _realizar_handshake(int socket, char * id_cpu, enum codigo_operacion operacion, enum codigo_operacion operacion_respuesta_esperada) {
    t_buffer * buffer = buffer_create(buffer_calculate_string_size_on_buffer(id_cpu));
    buffer_add_string(buffer, id_cpu);

    t_paquete * solicitud = crear_paquete(operacion, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, solicitud, 0);
    if (bytes_enviados <= 0) {
        log_error_and_abort(logger, "[CPU-KERNEL] Se ha producido un error al enviar el handshake al kernel. Socket: %d. Error: %s", socket, strerror(errno));
    }
    destruir_paquete(solicitud);

    t_paquete * respuesta = recibir_paquete(socket);
    if (respuesta->codigo_operacion != operacion_respuesta_esperada) {
        log_error_and_abort(logger, "[CPU-KERNEL] Error al realizar el handshake con el kernel. Se esperaba OpCode %d, se recibió %d", operacion_respuesta_esperada, respuesta->codigo_operacion);
    }
    char * id_cpu_recibido = buffer_read_string(respuesta->buffer, NULL);
    if (strcmp(id_cpu, id_cpu_recibido) != 0) {
        log_error_and_abort(logger, "[CPU-KERNEL] Error al realizar el handshake con el kernel. Se recibió un id_cpu [%s] distinto al enviado [%s]", id_cpu_recibido, id_cpu);
    }
    free(id_cpu_recibido);
    destruir_paquete(respuesta);
}

void _inicializar_cliente(char * id_cpu, char * config_ip, char * config_puerto, char * tipo, enum codigo_operacion opcode_handshake, enum codigo_operacion opcode_respuesta, int * socket_asociado, void * (*handler)(void *)) {
    char * ip = config_obtener_string_o_abortar(config_ip);
    char * puerto = config_obtener_string_o_abortar(config_puerto);

    log_debug(logger, "[CPU-KERNEL] Estableciendo conexión para %ss en %s:%s", tipo, ip, puerto);
    *socket_asociado = crear_conexion(ip, puerto);
    log_debug(logger, "[CPU-KERNEL] Se asigno el socket %d para la conexión de %ss", *socket_asociado, tipo);
    _realizar_handshake(*socket_asociado, id_cpu, opcode_handshake, opcode_respuesta);
    log_debug(logger, "[CPU-KERNEL] Conexión para %ss establecida! Socket: %d", tipo, *socket_asociado);

    pthread_t hilo;
    int error_code = pthread_create(&hilo, NULL, handler, NULL);
    if (error_code != 0) {
        log_error_and_abort(logger, "[CPU-KERNEL] Error al crear hilo de %s", tipo);
    }

    pthread_detach(hilo);
}

void inicializar_cliente_dispatch(char * id_cpu) {
    _inicializar_cliente(
        id_cpu,
        "IP_KERNEL",
        "PUERTO_KERNEL_DISPATCH",
        "DISPATCH",
        CONEXION_CPU_DISPATCH,
        RESPUESTA_CONEXION_CPU_DISPATCH,
        &socket_despachos,
        (void *)procesar_despachos);
}

void inicializar_cliente_interrupt(char * id_cpu) {
    _inicializar_cliente(
        id_cpu,
        "IP_KERNEL",
        "PUERTO_KERNEL_INTERRUPT",
        "INTERRUPT",
        CONEXION_CPU_INTERRUPT,
        RESPUESTA_CONEXION_CPU_INTERRUPT,
        &socket_interrupciones,
        (void *)procesar_interrupciones);
}