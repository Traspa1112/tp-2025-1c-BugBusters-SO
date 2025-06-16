#include <utils/archivos.h>

bool existe_directorio(char *path){
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

void crear_directorio_si_no_existe(char *path){
    if (!existe_directorio(path)) {
        if (mkdir(path, 0755) != 0) {
            log_error_and_abort(logger, "Error al crear el directorio [%s]", path);
        }
    }
}

bool existe_archivo(char *path){
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

void crear_archivo_si_no_existe(char *path){
    if (existe_archivo(path)) {
        FILE *archivo = txt_open_for_append(path);

        if(archivo == NULL){
            log_error_and_abort(logger, "Error al crear el archivo [%s]", path);
        }

        txt_close_file(archivo);
    }
}