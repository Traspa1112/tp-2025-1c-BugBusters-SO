#ifndef MEMORIA_MEMORIA_H_

#define MEMORIA_MEMORIA_H_

#include <commons/bitarray.h>
#include <commons/collections/dictionary.h>
#include <commons/collections/queue.h>
#include <commons/memory.h>
#include <pthread.h>
#include <stdint.h>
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
} t_memconfig;

extern t_memconfig memconfig;
extern t_bitarray * bitmap_frames;
extern uint32_t frames_totales;
extern uint32_t frames_disponibles;
extern t_dictionary * procesos;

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
    t_queue * offsets_swap; // Guarda las posiciones a moverse desde la ultima pagina de swap para encontrar la siguiente (el primer elemento es la primera pagina)
} t_proceso;

bool verificar_configuracion(char * key);
bool es_puerto_valido(int port);
void inicializar_configuracion();
void inicializar_memoria();
void finalizar_memoria();
uint32_t crear_tablas_y_asignar_frames(t_tabla_paginas * tabla_actual, uint32_t cantidad_paginas, uint32_t nivel_tabla);
void destruir_tablas_y_liberar_frames(t_tabla_paginas * tabla_actual, uint32_t nivel_tabla);
void * calcular_puntero_con_frame(uint32_t frame);
uint32_t calcular_frame_con_puntero(void * puntero);
uint32_t asignar_frame();
void liberar_frame(uint32_t i);
void inicializar_metricas(t_metricas * metricas);
char ** leer_instrucciones(char * path, uint32_t * cantidad_instrucciones);
uint8_t crear_proceso(uint32_t pid, char * codigo, uint32_t tamanio);
void liberar_proceso(uint32_t pid);
void hacer_memory_dump_proceso(uint32_t pid_original);
char * recuperar_instruccion(uint32_t pid_original, uint32_t pc);
uint32_t recuperar_frame(uint32_t pid_original, uint32_t entradas_tablas[]);
void liberar_estructura_proceso(void * proceso);
void escritura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, char * contenido, uint32_t longitud_contenido);
char * lectura_memoria_usuario(uint32_t pid_original, uint32_t frame, uint32_t offset, uint32_t longitud_contenido);
void enviar_proceso_a_swap(uint32_t pid_original);
void recorrer_tablas_y_llevar_a_swap(FILE * archivo, t_queue * offsets_swap, t_tabla_paginas * tabla_actual, uint32_t nivel_tabla);
uint8_t recuperar_proceso_de_swap(uint32_t pid_original);
void recorrer_tablas_y_recuperar_de_swap(FILE * archivo, t_queue * offsets_swap, t_tabla_paginas * tabla_actual, uint32_t nivel_tabla);
void recorrer_tablas_y_hacer_dump(FILE * archivo, t_tabla_paginas * tabla_actual, uint32_t nivel_tabla);
void espero_retardo_memoria();
void espero_retardo_swap();

#endif