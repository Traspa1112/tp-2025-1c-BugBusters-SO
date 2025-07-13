#include <ciclo_ejecucion.h>

void check_interrupts() {
    mutex_lock_or_error(&lock_flag_interrupcion_pendiente);
    if (interrupcion_pendiente) {
        // TODO: Atender interrupción
        sem_post_or_error(&sem_interrupcion_esperando_ser_atendida);
    }
    mutex_unlock_or_error(&lock_flag_interrupcion_pendiente);
}

bool fetch()(instruccion_cpu_t * instruccion, t_list ** argumentos) {
    t_buffer * buffer = NULL;

    /* Buscar operacion con el PC actual */
    // Log obligatorio
    log_info(logger, "## PID: %d - FETCH - Program Counter: %d", estado_cpu.pid, estado_cpu.pc);

    bool fetch_ok = memoria_obtener_instruccion(estado_cpu.pc, &buffer);
    if (!fetch_ok) {
        if (buffer != NULL) {
            buffer_destroy(buffer);
        }

        log_error(logger, "Error al obtener instrucción en el PC: %d", estado_cpu.pc);
        return false;
    }

    /* Decodificar operacion */
    *instruccion = decodificar_instruccion(buffer, argumentos);
    if (buffer != NULL) {
        buffer_destroy(buffer);
    }

    return true;
}

void ejecutar_proceso(uint32_t pid, uint32_t pc) {
    /*
    fetch();
    decode();
    execute();
    check_interrupts();*/
}