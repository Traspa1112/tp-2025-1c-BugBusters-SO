#ifndef MEMORIA_MEMORIA_H_

#define MEMORIA_MEMORIA_H_

#define LINEA_MAXIMA 1024
#define MEMORY_SUCCESS (uint8_t)1U
#define MEMORY_FAILURE (uint8_t)0U

#include <commons/bitarray.h>
#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <commons/memory.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <sys/mman.h>
#include <utils/archivos.h>
#include <utils/init.h>
#include <utils/int.h>
#include <utils/timestamp.h>

typedef struct {
    int puerto_memoria;                     // Puerto al cual otros módulos se deberán conectar con la memoria
    int tamanio_memoria;                    // Tamaño expresado en bytes del espacio de usuario de la memoria.
    int tamanio_pagina;                     // Tamaño de las páginas en bytes.
    int entradas_por_tabla;                 // Cantidad de entradas de cada tabla de páginas.
    int cantidad_niveles;                   // Cantidad de niveles de tablas de páginas
    int retardo_memoria;                    // Tiempo en milisegundos que deberá esperarse antes de responder una petición de memoria
    char * direccion_archivo_swap;          // Path donde se encuentra el archivo de swapfile.bin
    int retardo_swap;                       // Tiempo en milisegundos que deberá esperarse antes de responder una petición de SWAP
    char * log_level;                       // Nivel de detalle máximo a mostrar. Compatible con log_level_from_string()
    char * direccion_carpeta_dump;          // Path donde se almacenarán los archivos de DUMP
    char * direccion_carpeta_instrucciones; // Path donde se encuentran los scripts de instrucciones
    int tamanio_swap;
} t_memconfig;

extern t_memconfig memconfig;
extern t_bitarray * bitmap_frames;
extern uint32_t frames_totales;
extern uint32_t frames_disponibles;
extern t_dictionary * procesos;
extern pthread_mutex_t mtx_diccionario_procesos;

typedef struct {
    void ** elementos;
} t_tabla_paginas;

typedef struct {
    uint32_t accesos_tablas;
    uint32_t instrucciones_solicitadas;
    uint32_t bajadas_swap;
    uint32_t subidas_memoria;
    uint32_t lecturas_memoria;
    uint32_t escrituras_memoria;
} t_metricas;

typedef struct {
    t_tabla_paginas * tabla_inicial; // Puntero al inicio de la primera tabla de paginas
    bool esta_en_memoria;            //'Booleano' que indica si el proceso esta cargado en memoria o en swap
    t_metricas * metricas;
    char ** instrucciones;
    uint32_t cantidad_instrucciones;
    uint32_t cantidad_paginas;
    pthread_mutex_t mtx_proceso;
} t_proceso;

typedef void (*t_operacion_tabla)(void *, uint32_t *);

typedef struct {
    void * argumentos;
    t_operacion_tabla op;
} t_operacion_tabla_argumentos;

typedef void (*t_liberador)(uint32_t);

typedef void (*t_destructor_proceso)(t_proceso *);

void inicializar_memoria();
void finalizar_memoria();
uint8_t lectura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, uint32_t longitud_contenido, void ** return_val);
uint8_t escritura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, void * contenido, uint32_t longitud_contenido);
uint8_t recuperar_frame(uint32_t pid_original, uint32_t entradas_tablas[], uint32_t * return_val);
uint8_t recuperar_instruccion(uint32_t pid_original, uint32_t pc, char ** return_val);
uint8_t crear_proceso(uint32_t pid_original, char * codigo, uint32_t tamanio);
char ** leer_instrucciones(char * path, uint32_t * cantidad_instrucciones);
void inicializar_metricas(t_metricas * metricas);
uint32_t crear_tablas_y_asignar_frames(t_tabla_paginas * tabla_actual, uint32_t cantidad_paginas, uint32_t nivel_tabla);
uint8_t liberar_proceso(t_proceso * proceso, t_destructor_proceso destructor);
void liberar_estructura_proceso(t_proceso * proceso, t_destructor_proceso destructor);
void destruir_tablas_y_liberar(t_tabla_paginas * tabla_actual, uint32_t nivel_tabla, t_liberador liberador);
void liberar_proceso_memoria(t_proceso * proceso);
uint8_t hacer_memory_dump_proceso(uint32_t pid_original);
void hacer_dump(void * archivo_void, uint32_t * pagina);
void recorrer_tablas_y_realizar_operacion(t_tabla_paginas * tabla_actual, uint32_t nivel_tabla, t_operacion_tabla_argumentos * operacion);
void * calcular_puntero_con_frame(uint32_t frame);
bool reservar_frames(uint32_t paginas);
void disponibilizar_frames(uint32_t paginas);
uint32_t asignar_frame();
void liberar_frame(uint32_t i);
void espero_retardo_memoria();

#endif