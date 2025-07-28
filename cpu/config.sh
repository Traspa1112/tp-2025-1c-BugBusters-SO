#!/bin/bash

# ==============================================================================
# SCRIPT DE COPIA Y CONFIGURACIÓN DE PRUEBAS
# ==============================================================================
# Este script copia archivos de configuración y binarios de CPU,
# además de permitir la sustitución de IPs desde variables de entorno.
# También incluye validación de configuraciones y una opción de ayuda.
#
# Uso: ./tu_script.sh <tipo_config> [numero_cpu]
# Ejemplos:
#   ./tu_script.sh ESTABILIDAD_GENERAL         (Para config general)
#   ./tu_script.sh ESTABILIDAD_GENERAL 1       (Para config y binario de CPU 1)
#   ./tu_script.sh PLANI_CORTO_PLAZO 2         (Para config y binario de CPU 2)
#   ./tu_script.sh --help                      (Muestra esta ayuda)
#
# Variables de Entorno para IPs (opcional):
#   export IP_KERNEL="192.168.1.100"
#   export IP_MEMORIA="192.168.1.101"
# ==============================================================================

# ------------------------------------------------------------------------------
# Lista de Configuraciones Válidas
# ------------------------------------------------------------------------------
# Estas son las carpetas de configuración que tu script puede manejar.
# Asegúrate de que esta lista refleje exactamente los nombres de tus carpetas.
declare -a CONFIGS_VALIDAS=(
    "ESTABILIDAD_GENERAL"
    "MEMORIA_BASE"
    "MEMORIA_BASE_TLB"
    "MEMORIA_IO"
    "PLANI_CORTO_PLAZO"
    "PLANI_LYM_PLAZO"
)

# ------------------------------------------------------------------------------
# Función para mostrar la Ayuda y Opciones Válidas
# ------------------------------------------------------------------------------
mostrar_ayuda() {
    echo "Uso: $0 <tipo_config> [numero_cpu]"
    echo ""
    echo "Copia archivos de configuración y binarios de CPU, y sustituye IPs."
    echo ""
    echo "Opciones disponibles para <tipo_config>:"
    for config in "${CONFIGS_VALIDAS[@]}"; do
        echo "  - $config"
    done
    echo ""
    echo "Argumentos:"
    echo "  <tipo_config>  : El nombre de la configuración a usar (ver lista arriba)."
    echo "  [numero_cpu]   : Opcional. El número de CPU (ej. 1, 2, 3). Si se especifica y es diferente de 1,"
    echo "                   creará una carpeta 'cpuX/' y copiará el binario 'cpu' y 'config.cfg' dentro."
    echo ""
    echo "Variables de Entorno para IPs (opcional, sobrescriben valores en config.cfg):"
    echo "  export IP_KERNEL=\"127.0.0.1\""
    echo "  export IP_MEMORIA=\"127.0.0.1\""
    echo ""
    echo "Ejemplos de uso:"
    echo "  $0 ESTABILIDAD_GENERAL"
    echo "  $0 ESTABILIDAD_GENERAL 1"
    echo "  $0 PLANI_CORTO_PLAZO 2"
    echo "  $0 --help"
    exit 0
}

# ------------------------------------------------------------------------------
# 1. Validación de Argumentos y `--help`
# ------------------------------------------------------------------------------
if [ -z "$1" ] || [ "$1" == "--help" ]; then
    mostrar_ayuda
fi

TIPO_CONFIG="$1"
NUM_CPU="$2"
DIR_BASE="./configs/$TIPO_CONFIG"
ARCHIVO_BIN_CPU="./bin/cpu" # Ruta fija del binario de CPU

# Verificar si la configuración ingresada es válida
config_es_valida=false
for config in "${CONFIGS_VALIDAS[@]}"; do
    if [ "$config" == "$TIPO_CONFIG" ]; then
        config_es_valida=true
        break
    fi
done

if [ "$config_es_valida" == "false" ]; then
    echo "Error: La configuración '$TIPO_CONFIG' no es válida."
    echo "----------------------------------------------------"
    mostrar_ayuda # Muestra la ayuda y sale con error
fi

# ------------------------------------------------------------------------------
# 2. Determinación de Rutas de Configuración
# ------------------------------------------------------------------------------
RUTA_CONFIG_ORIGEN_BASE="${DIR_BASE}/config.cfg"
RUTA_CONFIG_ORIGEN_CPU=""

if [ -n "$NUM_CPU" ]; then
    RUTA_CONFIG_ORIGEN_CPU="${DIR_BASE}/config.cfg.cpu${NUM_CPU}"
fi

ARCHIVO_CONFIG_DESTINO="config.cfg" # Nombre del archivo de destino por defecto

# Si hay un NUM_CPU y no es 1, creamos una subcarpeta
if [ -n "$NUM_CPU" ] && [ "$NUM_CPU" -ne 1 ]; then
    DIR_DESTINO="cpu${NUM_CPU}"
    mkdir -p "$DIR_DESTINO" || { echo "Error: No se pudo crear el directorio '$DIR_DESTINO'."; exit 1; }
    ARCHIVO_CONFIG_DESTINO="${DIR_DESTINO}/config.cfg"
    echo "Creando carpeta para CPU ${NUM_CPU} en: $DIR_DESTINO"
fi

# ------------------------------------------------------------------------------
# 3. Copia de Configuración (con prioridad CPU específica)
# ------------------------------------------------------------------------------
CONFIG_ENCONTRADA=""

if [ -n "$RUTA_CONFIG_ORIGEN_CPU" ] && [ -f "$RUTA_CONFIG_ORIGEN_CPU" ]; then
    CONFIG_ENCONTRADA="$RUTA_CONFIG_ORIGEN_CPU"
    echo "Usando configuración específica para CPU ${NUM_CPU}: $CONFIG_ENCONTRADA"
elif [ -f "$RUTA_CONFIG_ORIGEN_BASE" ]; then
    CONFIG_ENCONTRADA="$RUTA_CONFIG_ORIGEN_BASE"
    echo "Usando configuración base: $CONFIG_ENCONTRADA"
else
    echo "Error: No se encontró ninguna configuración para '$TIPO_CONFIG'."
    if [ -n "$NUM_CPU" ]; then
        echo "Intentados: '$RUTA_CONFIG_ORIGEN_CPU' y '$RUTA_CONFIG_ORIGEN_BASE'."
    fi
    exit 1
fi

# Copia la configuración
cp "$CONFIG_ENCONTRADA" "$ARCHIVO_CONFIG_DESTINO" || { echo "Error al copiar '$CONFIG_ENCONTRADA'."; exit 1; }
echo "Copiado: '$CONFIG_ENCONTRADA' a '$ARCHIVO_CONFIG_DESTINO'"

# ------------------------------------------------------------------------------
# 4. Sustitución de IPs en la Configuración
# ------------------------------------------------------------------------------
echo "Aplicando variables de entorno de IP..."
# Itera sobre todas las variables de entorno que comienzan con 'IP_'
for var in $(env | grep '^IP_' | cut -d'=' -f1); do
    KEY=$(echo "$var" | sed 's/^IP_//') # Obtiene la parte después de "IP_" (ej. KERNEL, MEMORIA)
    VALUE="${!var}"                      # Obtiene el valor de la variable de entorno

    # Usamos sed para reemplazar IP_<CLAVE> con el valor de la variable
    sed -i "s|IP_${KEY}=.*|IP_${KEY}=${VALUE}|" "$ARCHIVO_CONFIG_DESTINO"
    echo "  - Reemplazado IP_${KEY} con ${VALUE} en $ARCHIVO_CONFIG_DESTINO"
done

# ------------------------------------------------------------------------------
# 5. Copia del Binario de CPU (si aplica)
# ------------------------------------------------------------------------------
if [ -n "$NUM_CPU" ]; then
    if [ -f "$ARCHIVO_BIN_CPU" ]; then
        if [ "$NUM_CPU" -ne 1 ]; then
            cp "$ARCHIVO_BIN_CPU" "$DIR_DESTINO/" || { echo "Error al copiar binario de CPU a '$DIR_DESTINO'."; exit 1; }
            echo "Copiado binario de CPU a: $DIR_DESTINO/"
        else
            echo "No se copia binario de CPU para CPU 1 (se asume en PATH o directorio actual)."
        fi
    else
        echo "Advertencia: No se encontró el binario de CPU en '$ARCHIVO_BIN_CPU'. No se copió."
    fi
fi

echo "----------------------------------------------------"

if [ "$NUM_CPU" -ne 1 ]; then
    echo "Comando a ejecutar: cd cpu$NUM_CPU && ./cpu cpu${NUM_CPU}"
else
    echo "Comando a ejecutar: ./bin/cpu cpu${NUM_CPU}"
fi