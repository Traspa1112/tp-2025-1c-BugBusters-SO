#include <utils/locks.h>

void mutex_init_or_error(pthread_mutex_t * lock) {
    if (pthread_mutex_init(lock, NULL) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el mutex. Error: %s", strerror(errno));
    }
}

void mutex_lock_or_error(pthread_mutex_t * lock) {
    log_trace(logger, "El hilo %ld pide bloquear el mutex %p", syscall(SYS_gettid), lock);
    if (pthread_mutex_lock(lock) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al tomar el lock mutex. Error: %s", strerror(errno));
    }
    log_trace(logger, "El hilo %ld bloquea el mutex %p", syscall(SYS_gettid), lock);
}

void mutex_unlock_or_error(pthread_mutex_t * lock) {
    log_trace(logger, "El hilo %ld desbloquea el mutex %p", syscall(SYS_gettid), lock);
    if (pthread_mutex_unlock(lock) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al liberar el lock mutex. Error: %s", strerror(errno));
    }
}

void sem_init_or_error(sem_t * sem, int shared, unsigned int value) {
    if (sem_init(sem, shared, value) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al inicializar el semaforo. Error: %s", strerror(errno));
    }
}

void sem_wait_or_error(sem_t * sem) {
    log_trace(logger, "El hilo %ld espera el semaforo %p", syscall(SYS_gettid), sem);
    if (sem_wait(sem) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al tomar el semaforo. Error: %s", strerror(errno));
    }
    log_trace(logger, "El hilo %ld pasa el semaforo %p", syscall(SYS_gettid), sem);
}

void sem_post_or_error(sem_t * sem) {
    log_trace(logger, "El hilo %ld senala el semaforo %p", syscall(SYS_gettid), sem);
    if (sem_post(sem) != 0) {
        log_error_and_abort(logger, "Se ha producido un error al liberar el semaforo. Error: %s", strerror(errno));
    }
}