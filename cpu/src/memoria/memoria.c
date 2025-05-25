#include <memoria/memoria.h>
#include <utils/comunicaciones.h>

static int fd_memoria;

void inicializar_memoria(const char* ip, const char* puerto)
{
    fd_memoria =  crear_conexion((char*)ip, (char*)puerto);
    // No es necesario revisar el socket porque crear_conexion() asegura que 
    // el socket está conectado.
}