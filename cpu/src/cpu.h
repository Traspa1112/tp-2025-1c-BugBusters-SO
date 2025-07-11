#ifndef __CPU_H
#define __CPU_H
#include <stdbool.h>
#include <stdint.h>
#include <pthread.h>
#include <memoria/mmu.h>

typedef enum {
    SYSCALL_NINGUNA,
    SYSCALL_IO,
    SYSCALL_INIT_PROC,
    SYSCALL_DUMP_MEMORY,
    SYSCALL_EXIT
} tipo_syscall_t;

typedef union 
{
    struct io 
    {
        /**
         * El nombre del dispositivo a esperar 
         * */
        const char* nombre_dispositivo;
        /**
         * Tiempo de demora de la operación de I/O
         */
        uint32_t tiempo;
    } io;

    struct init_proc
    {
        /**
         * Nombre del archivo con las instrucciones del proceso
         */
        const char* archivo_instrucciones;
        /**
         * Tamaño del proceso en memoria
         */
        uint32_t tamanio;
    } init_proc; 
} syscall_data_t;

typedef struct {
    tipo_syscall_t tipo;
    syscall_data_t* informacion;
} syscall_t;

typedef enum {
    ERROR,
    MOTIVO_INTERRUPCION,
    MOTIVO_SYSCALL,
} motivo_desalojo_t;

typedef struct {
    uint32_t pid;
    uint32_t pc;
    motivo_desalojo_t motivo;
    syscall_t* syscall;
} estado_proceso_t;

/**
 * Notifica a la CPU que una interrupción se solicitó para el proceso dado su ID.
 * @param pid    Proceso a ser interrumpido.
 * 
 * @returns TRUE si el proceso recibe la interrupción, falso en caso contrario.
 */
bool notificar_interrupcion(uint32_t pid);

/**
 * Despacha un nuevo proceso a la CPU. Retorna cuando finaliza la ejecución del proceso
 * en esta ráfaga de CPU.
 * @param   pid     ID del proceso a despachar.
 * @param   pc      Contador de programa del proceso.
 * 
 * @return  Estado del proceso finalizado.
 */
estado_proceso_t* despachar_proceso(uint32_t pid, uint32_t pc);

/**
 * Libera el estado del proceso devuelto por despachar_proceso(2);
 * 
 * @param   estado_proceso  Puntero al estado de proceso a liberar;
 */
void liberar_estado_proceso(estado_proceso_t* estado_proceso);
/**
 * Crea el hilo que atiende la CPU y su operacion.
 * 
 * @param   id_cpu      ID de la CPU. 
 * @return  Referencia al hilo de la CPU.
 * @throw   SIGABRT
 */
pthread_t crear_hilo_cpu(char*  id_cpu);

void inicializar_estado_cpu();

#endif