#include <kernel/inicializaciones.h>

void _realizar_handshake(int socket, char * id_cpu, enum codigo_operacion operacion, enum codigo_operacion operacion_respuesta_esperada) {
    t_buffer * buffer = buffer_create(buffer_calculate_string_size_on_buffer(id_cpu));
    buffer_add_string(buffer, id_cpu);

    t_paquete * solicitud = crear_paquete(operacion, buffer);
    ssize_t bytes_enviados = enviar_paquete(socket, solicitud, 0);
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

void inicializar_cliente_dispatch(char * id_cpu) {
    char * ip_kernel = config_obtener_string_o_abortar("IP_KERNEL");
    char * puerto_dispatch = config_obtener_string_o_abortar("PUERTO_KERNEL_DISPATCH");

    log_debug(logger, "[CPU-KERNEL] Estableciendo conexión para DISPATCHs en %s:%s...", ip_kernel, puerto_dispatch);
    int socket = crear_conexion(ip_kernel, puerto_dispatch);
    log_debug(logger, "[CPU-KERNEL] Se asigno el socket %d para la conexión de DISPATCHs", socket);
    _realizar_handshake(socket, id_cpu, CONEXION_CPU_DISPATCH, RESPUESTA_CONEXION_CPU_DISPATCH);
    log_debug(logger, "[CPU-KERNEL] Conexión para DISPATCHs establecida! Socket: %d", socket);

    pthread_t hilo;
    // FIXME: Definir método para el hilo de dispatch
    int error_code = pthread_create(&hilo, NULL, procesar_despachos, NULL);
    if (error_code != 0) {
        log_error_and_abort(logger, "[CPU-KERNEL] Error al crear hilo de dispatch");
    }

    pthread_detach(hilo);
}

void inicializar_cliente_interrupt(char * id_cpu) {
    char * ip_kernel = config_obtener_string_o_abortar("IP_KERNEL");
    char * puerto_interupt = config_obtener_string_o_abortar("PUERTO_KERNEL_INTERRUPT");

    log_debug(logger, "[CPU-KERNEL] Estableciendo conexión para INTERRUPTs en %s:%s...", ip_kernel, puerto_interupt);
    int socket = crear_conexion(ip_kernel, puerto_interupt);
    log_debug(logger, "[CPU-KERNEL] Se asigno el socket %d para la conexión de INTERRUPTs", socket);
    _realizar_handshake(socket, id_cpu, CONEXION_CPU_INTERRUPT, RESPUESTA_CONEXION_CPU_INTERRUPT);
    log_debug(logger, "[CPU-KERNEL] Conexión para INTERRUPTs establecida! Socket: %d", socket);

    pthread_t hilo;
    // FIXME: Definir método para el hilo de dispatch
    int error_code = pthread_create(&hilo, NULL, procesar_interrupciones, NULL);
    if (error_code != 0) {
        log_error_and_abort(logger, "[CPU-KERNEL] Error al crear hilo de interrupciones");
    }

    pthread_detach(hilo);
}