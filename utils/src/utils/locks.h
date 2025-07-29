#ifndef UTILS_LOCKS_H_
#define UTILS_LOCKS_H_

#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <string.h>
#include <utils/logs.h>
#include <sys/types.h>
#include <sys/syscall.h>
#include <unistd.h>

void mutex_init_or_error(pthread_mutex_t * lock);
void mutex_lock_or_error(pthread_mutex_t * lock);
void mutex_unlock_or_error(pthread_mutex_t * lock);

void sem_init_or_error(sem_t * sem, int shared, unsigned int value);
void sem_wait_or_error(sem_t * sem);
void sem_post_or_error(sem_t * sem);

#endif