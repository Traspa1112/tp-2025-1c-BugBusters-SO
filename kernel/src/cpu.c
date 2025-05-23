#include <cpu.h>
t_dictionary * cpus_pendientes;
t_list * cpus;
pthread_mutex_t lock_cpus_pendientes;
pthread_mutex_t lock_cpus;

typedef struct {
    int socket_dispatch;
    int socket_interrupt;
    char * identificador;
} cpu_t;

bool estaCompleto(cpu_t * cpu) {
    return cpu->socket_dispatch > -1 && cpu->socket_interrupt > -1;
}

void init_cpu() {
    cpus_pendientes = dictionary_create();
    cpus = list_create();
    if (pthread_mutex_init(&lock_cpus_pendientes, NULL) == -1) {
        log_error_and_abort(logger, "Se producido un error al inicializar el mutex_lock para el diccionario de cpus_pendientes. Error: %s", strerror(errno));
    }

    if (pthread_mutex_init(&lock_cpus, NULL) == -1) {
        log_error_and_abort(logger, "Se producido un error al inicializar el mutex_lock para la lista de cpus. Error: %s", strerror(errno));
    }
}

void * manejar_conexion_inicial_cpu_dispatch(void * _socket) {
    int socket = *((int *)_socket);
    manejar_conexion_inicial_cpu(socket, true);
}

void * manejar_conexion_inicial_cpu_interrupt(void * _socket) {
    int socket = *((int *)_socket);
    manejar_conexion_inicial_cpu(socket, false);
}

void * manejar_conexion_inicial_cpu(int socket, bool esDispatch) {
    // FIXME: Agregar semáforos
    t_paquete * paquete = recibir_paquete(socket);
    // FIXME: Revisar cómo quedan los códigos de operación
    if (paquete->codigo_operacion != CONEXION_CPU_DISPATCH) {
        destruir_paquete(paquete);
        // TODO Probablemente haya que matar solo al hilo. Revisar
        log_error_and_abort(logger, "Se ha recibido un código de operación inválido en el socket para entablar la conexión desde CPU Dispatch");
    }

    char * identificador_cpu = buffer_read_string(paquete->buffer, NULL);
    destruir_paquete(paquete);

    pthread_mutex_lock(&lock_cpus_pendientes); // FIXME: Evaluar error devuelto
    cpu_t * cpu = dictionary_get(cpus_pendientes, identificador_cpu);
    if (cpu == NULL) {
        // CPU no fue creada
        cpu = malloc(sizeof(cpu_t));
        cpu->socket_dispatch = -1;
        cpu->socket_interrupt = -1;
        cpu->identificador = identificador_cpu;
        dictionary_put(cpus_pendientes, cpu);
    }

    pthread_mutex_unlock(&lock_cpus_pendientes); // FIXME: Evaluar error devuelto

    if (esDispatch) {
        cpu->socket_dispatch = socket;
    } else {
        cpu->socket_interrupt = socket;
    }

    if (!estaCompleto(cpu)) {
        pthread_mutex_lock(&lock_cpus); // FIXME: Evaluar error devuelto
        list_add(cpus, cpu);
        pthread_mutex_unlock(&lock_cpus); // FIXME: Evaluar error devuelto
    }

    // FIXME: Revisar qué log va acá
    log_info(logger, "CPU conectado: %s", identificador_cpu);
    free(identificador_cpu);
}