#include <memoria.h>
#define KEY_PUERTO_ESCUCHA "PUERTO_ESCUCHA"
#define KEY_TAMANIO_MEMORIA "TAM_MEMORIA"
#define KEY_TAMANIO_PAGINA "TAM_PAGINA"
#define KEY_ENTRADAS_POR_TABLA "ENTRADAS_POR_TABLA"
#define KEY_CANTIDAD_NIVELES "CANTIDAD_NIVELES"
#define KEY_RETARDO_MEMORIA "RETARDO_MEMORIA"
#define KEY_PATH_SWAPFILE "PATH_SWAPFILE"
#define KEY_RETARDO_SWAP "RETARDO_SWAP"
#define KEY_LOG_LEVEL "LOG_LEVEL"
#define KEY_PATH_INSTRUCCIONES "PATH_INSTRUCCIONES"
#define KEY_DUMP_PATH "DUMP_PATH"

void* memoria_principal;

pthread_mutex_t mtx_tabla_frames;
int* tabla_frames; //Tiene el estado de los frames: 0 disponible, 1 ocupado

int frames_totales;

pthread_mutex_t mtx_asignacion_frames;
int frames_disponibles;

t_memconfig memconfig;

pthread_mutex_t mtx_diccionario_procesos;
t_dictionary* procesos;

bool verificar_configuracion(char* key){
    bool tiene_configuracion = config_has_property(config, key);

    if(!tiene_configuracion){
        log_error_and_abort(logger, "La configuracion [%s] es requerida", key);
    }
    
    return tiene_configuracion;
}

bool es_puerto_valido(int port){
    return port >= 1024 && port <= 65535;
}

void inicializar_configuracion(){
    if(config == NULL){
        log_error_and_abort(logger, "La configuracion de la memoria es requerida");
        return;
    }

    verificar_configuracion(KEY_PUERTO_ESCUCHA);
    verificar_configuracion(KEY_TAMANIO_MEMORIA);
    verificar_configuracion(KEY_TAMANIO_PAGINA);
    verificar_configuracion(KEY_ENTRADAS_POR_TABLA);
    verificar_configuracion(KEY_CANTIDAD_NIVELES);
    verificar_configuracion(KEY_RETARDO_MEMORIA);
    verificar_configuracion(KEY_PATH_SWAPFILE);
    verificar_configuracion(KEY_RETARDO_SWAP);
    verificar_configuracion(KEY_LOG_LEVEL);
    verificar_configuracion(KEY_DUMP_PATH);
    verificar_configuracion(KEY_PATH_INSTRUCCIONES);

    memconfig.puerto_memoria = config_get_int_value(config, KEY_PUERTO_ESCUCHA);
    memconfig.tamanio_memoria = config_get_int_value(config, KEY_TAMANIO_MEMORIA);
    memconfig.tamanio_pagina = config_get_int_value(config, KEY_TAMANIO_PAGINA);
    memconfig.entradas_por_tabla = config_get_int_value(config, KEY_ENTRADAS_POR_TABLA);
    memconfig.cantidad_niveles = config_get_int_value(config, KEY_CANTIDAD_NIVELES);
    memconfig.retardo_memoria = config_get_int_value(config, KEY_RETARDO_MEMORIA);
    memconfig.direccion_archivo_swap = config_get_string_value(config, KEY_PATH_SWAPFILE);
    memconfig.retardo_swap = config_get_int_value(config, KEY_RETARDO_SWAP);
    memconfig.log_level = config_get_string_value(config, KEY_LOG_LEVEL);
    memconfig.direccion_carpeta_dump = config_get_string_value(config, KEY_DUMP_PATH);
    memconfig.direccion_carpeta_instrucciones = config_get_string_value(config, KEY_PATH_INSTRUCCIONES);



    es_puerto_valido(memconfig.puerto_memoria);

    crear_archivo_si_no_existe(memconfig.direccion_archivo_swap);
    crear_directorio_si_no_existe(memconfig.direccion_carpeta_dump);
    crear_directorio_si_no_existe(memconfig.direccion_carpeta_instrucciones);
    
}

void inicializar_memoria(){
    memoria_principal = malloc(memconfig.tamanio_memoria);

    if(!memoria_principal){
        log_error_and_abort(logger, "No se logro reservar la memoria principal");
        return;
    }

    if(memconfig.tamanio_memoria % memconfig.tamanio_pagina != 0){ //Hace falta chequear o se asume que esta bien?
        log_error_and_abort(logger, "El tamanio de memoria debe ser divisible por el tamanio de pagina");
        return;
    }
    procesos = dictionary_create();
    frames_totales = memconfig.tamanio_memoria / memconfig.tamanio_pagina; 
    frames_disponibles = frames_totales;
    tabla_frames = (int*) calloc(frames_totales, sizeof(int));
    pthread_mutex_init(&mtx_asignacion_frames, NULL);
    pthread_mutex_init(&mtx_tabla_frames, NULL);
    pthread_mutex_init(&mtx_diccionario_procesos, NULL);
}

void liberar_proceso(char * pid){
    t_proceso* proceso = (t_proceso*)dictionary_get(procesos, pid);
    int cantidad_paginas = proceso->cantidad_paginas;
    log_info(logger, "## PID: %s - Proceso Destruido - Métricas - Acc.T.Pag: %d; Inst.Sol.: %d; SWAP: %d; Mem.Prin.: %d; Lec.Mem.: %d; Esc.Mem.: %d", pid, proceso->metricas->accesos_tablas, proceso->metricas->instrucciones_solicitadas, proceso->metricas->bajadas_swap, proceso->metricas->subidas_memoria, proceso->metricas->lecturas_memoria, proceso->metricas->escrituras_memoria);    
    free(proceso->metricas);
    for(int i = 0; i < proceso->cantidad_instrucciones; i++){
        free(proceso->instrucciones[i]);
    }
    free(proceso->instrucciones);
    destruir_tablas_y_liberar_frames(proceso->tabla_inicial, 1);
    free(proceso->tabla_inicial);
    pthread_mutex_lock(&mtx_asignacion_frames);
    frames_disponibles+= cantidad_paginas;
    pthread_mutex_unlock(&mtx_asignacion_frames);
    pthread_mutex_lock(&mtx_diccionario_procesos);
    dictionary_remove(procesos, pid);
    pthread_mutex_unlock(&mtx_diccionario_procesos);
    free(proceso);
}

//Devuelve 1 si se pudo crear el proceso, 0 si no
int crear_proceso(char* pid, char* codigo, int tamanio){
    int cantidad_paginas = (tamanio + (memconfig.tamanio_pagina - 1)) / memconfig.tamanio_pagina; //Se redondea para arriba el espacio solicitado
    pthread_mutex_lock(&mtx_asignacion_frames);
    if(frames_disponibles < cantidad_paginas){
        pthread_mutex_unlock(&mtx_asignacion_frames);
        return 0;
    }
    frames_disponibles-= cantidad_paginas;
    pthread_mutex_unlock(&mtx_asignacion_frames);
    t_proceso* proceso = (t_proceso*)malloc(sizeof(t_proceso));
    proceso->cantidad_paginas = cantidad_paginas;
    proceso->metricas = (t_metricas*)malloc(sizeof(t_metricas));
    inicializar_metricas(proceso->metricas);
    proceso->instrucciones = leer_instrucciones(codigo, &(proceso->cantidad_instrucciones));
    proceso->tabla_inicial = (t_tabla_paginas*)malloc(sizeof(t_tabla_paginas));
    crear_tablas_y_asignar_frames(proceso->tabla_inicial, cantidad_paginas, 1);
    proceso->esta_en_memoria = 1;
    pthread_mutex_lock(&mtx_diccionario_procesos);
    dictionary_put(procesos, pid, proceso);
    pthread_mutex_unlock(&mtx_diccionario_procesos);
    return 1;
}

char** leer_instrucciones(char* path, int* cantidad_instrucciones){
    FILE* file = fopen(path, "r");
    if(file == NULL){
        log_error_and_abort(logger,"No se pudo abrir el archivo de codigo"); //TODO Revisar que hacer si no se puede abrir el archivo
        return NULL;
    }
    int lineas = 1; // Se inicia en 1 para tener en cuenta la linea final que no debe tener un salto de linea
    char c;
    //Cuento la cantidad de lineas
    for (c = getc(file); c != EOF; c = getc(file)){
        if (c == '\n'){
            lineas = lineas + 1;
        }
    }
    fseek(file, 0, SEEK_SET);
    *cantidad_instrucciones = lineas;
    char** instrucciones = (char**)calloc(lineas, sizeof(char*));
    char buffer[256];
    int i = 0;
    while(fgets(buffer, 256, file)){
        int longitud = strcspn(buffer, "\n");
        char* instruccion = (char*)malloc((longitud+1) * sizeof(char)); //Se asigna solo el espacio que se necesita, se le agrega 1 para agregar el caracter de fin de linea
        strncpy(instruccion, buffer, longitud);
        strcat(instruccion, "\0");
        instrucciones[i] = instruccion;
    }
    fclose(file);

    return instrucciones;
}

void inicializar_metricas(t_metricas* metricas){
    metricas->accesos_tablas= 0;
    metricas->instrucciones_solicitadas=0;
    metricas->bajadas_swap=0;
    metricas->subidas_memoria=0;
    metricas->lecturas_memoria=0;
    metricas->escrituras_memoria=0;
}

//El nivel de la tabla inicial es 1
int crear_tablas_y_asignar_frames(t_tabla_paginas* tabla_actual, int cantidad_paginas, int nivel_tabla){
    if(nivel_tabla == memconfig.cantidad_niveles){
        int i = 0;
        tabla_actual->elementos = calloc(memconfig.entradas_por_tabla, sizeof(void*));
        while(cantidad_paginas && i < memconfig.entradas_por_tabla){
            tabla_actual->elementos[i] = calcular_puntero_con_frame(asignar_frame());
            cantidad_paginas--;
            i++;
        }
        return cantidad_paginas;
    }
    else{
        tabla_actual->elementos = calloc(memconfig.entradas_por_tabla, sizeof(t_tabla_paginas*));
        int i = 0;
        while(cantidad_paginas && i < memconfig.entradas_por_tabla){
            tabla_actual->elementos[i] = malloc(sizeof(t_tabla_paginas));
            cantidad_paginas = crear_tablas_y_asignar_frames((t_tabla_paginas*)tabla_actual->elementos[i], cantidad_paginas, nivel_tabla + 1);
            i++;
        }
        return cantidad_paginas;
    }
}

//Libera la memoria principal y destruye todas las tablas. Las tablas padres destruyen a sus elementos por lo que la tabla inicial no es liberada, eso debe hacerse despues de llamar este metodo en la destruiccion del proceso
void destruir_tablas_y_liberar_frames(t_tabla_paginas* tabla_actual, int nivel_tabla){
    if(tabla_actual->elementos == NULL){
        return;
    }
    if(nivel_tabla == memconfig.cantidad_niveles){
        int i = 0;
        while(i < memconfig.entradas_por_tabla && tabla_actual->elementos[i] != NULL){
            liberar_frame(calcular_frame_con_puntero(tabla_actual->elementos[i]));
            i++;
        }
        free(tabla_actual->elementos);
    }
    else{
        int i = 0;
        while(i < memconfig.entradas_por_tabla){
            destruir_tablas_y_liberar_frames((t_tabla_paginas*)tabla_actual->elementos[i], nivel_tabla + 1);
            free(tabla_actual->elementos[i]);
            i++;
        }
        free(tabla_actual->elementos);
    }
}

//Devuelve el puntero al inicio de un frame especifico
void* calcular_puntero_con_frame(int frame){
    return memoria_principal + (memconfig.tamanio_pagina * frame);
}

//Devuelve el numero de frame correspondiente a un puntero del inicio de un frame
int calcular_frame_con_puntero(void* puntero){
    return (memoria_principal - puntero)/memconfig.tamanio_pagina;
}

//Se asume que hay un frame libre ya que se chequea antes de empezar a asignar paginas
int asignar_frame(){
    int i = 0;
    pthread_mutex_lock(&mtx_tabla_frames);
    while(tabla_frames[i]){ //Busco un frame libre
        i++;
    }
    tabla_frames[i] = 1;
    pthread_mutex_unlock(&mtx_tabla_frames);
    return i;
}

void liberar_frame(int i){
    pthread_mutex_lock(&mtx_tabla_frames);
    tabla_frames[i] = 0;
    pthread_mutex_unlock(&mtx_tabla_frames);
}