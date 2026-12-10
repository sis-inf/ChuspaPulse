# 03. Guía completa de opciones de la línea de comandos

## Propósito y qué aprenderás en este capítulo

Aprenderás a usar las opciones de `chuspapulse`, combinarlas y entender sus errores.

**Requisitos previos:**

- Tener el proyecto compilado (ver el capítulo de instalación).
- Usar una terminal Linux. Las pruebas se hicieron en Ubuntu 22.04 sobre WSL2.
- Ejecutar los comandos desde la carpeta del proyecto.

## Explicación detallada paso a paso

### 1. Ver la ayuda

```bash
./build/bin/chuspapulse --help
```

![Ayuda de chuspapulse con la lista de opciones](./captura-01-ayuda.png)

En pantalla se ve la forma de uso y las opciones, cada una con una explicación corta. La opción `--config` funciona, pero no aparece en esta lista.

### 2. Tabla de opciones

| Opción | Para qué sirve | Valores |
|---|---|---|
| `-h`, `--help` | Muestra la ayuda | No lleva valor |
| `--version` | Muestra la versión | No lleva valor |
| `--once` | Hace una sola lectura y sale | No lleva valor |
| `--interval <ms>` | Tiempo entre lecturas, en milisegundos | 101 a 3600000 |
| `--format <fmt>` | Formato de salida con `--once` | `json`, `csv`, `prometheus`, `text` |
| `--config <ruta>` | Usa el archivo de configuración indicado | Un archivo que exista |
| `--metrics <lista>` | Métricas a recolectar, separadas por comas | `cpu`, `ram`, `disk` |
| `--port` | **No existe.** El puerto se cambia en `pulso.toml` | Produce error |

### 3. Combinaciones útiles

| Comando | Resultado |
|---|---|
| `--once --format json --metrics cpu,ram` | Una lectura en JSON |
| `--config otro.toml --once` | Una lectura en el formato definido en el archivo |
| `--config otro.toml --once --format text` | Una lectura en texto |
| `--config pulso.toml --interval 500` | El programa queda funcionando y lee cada 500 ms |

### 4. Qué prevalece sobre `pulso.toml`

- Sin `--config`, se lee el `pulso.toml` de la carpeta donde estás.
- `--interval` prevalece sobre `intervalo_segundos`. Ojo: `--interval` usa milisegundos y el archivo usa segundos.
- `--format` prevalece sobre `output_format`.
- El puerto se define en `puerto`, dentro de la sección `[http]`.

![Programa en puerto 9090 con intervalo de 500 ms](./captura-02-intervalo-puerto-metricas.png)

El archivo de prueba pedía el puerto 9090 y 20 segundos. En pantalla se ve el puerto 9090 (del archivo) y un intervalo de 500 ms (de `--interval`). También aparecen la base de datos, los umbrales de alertas y la dirección del servidor. Los avisos de batería y temperatura son normales en WSL. El programa se detuvo porque el comando usa `timeout 3`.

### 5. Códigos de salida

Después de un comando, escribe `echo $?` para ver el resultado.

| Código | Significado |
|---|---|
| `0` | Terminó correctamente |
| `1` | Hubo un error en las opciones |

Si usas `timeout` y el programa sigue funcionando al cumplirse el tiempo, verás `124`. Ese código es de `timeout`.

## Ejemplos completos

### Ejemplo 1: una lectura en JSON

**Datos de entrada:** formato `json`, métricas `cpu,ram`.

1. Abre la terminal en la carpeta del proyecto.
2. Ejecuta:

```bash
./build/bin/chuspapulse --once --format json --metrics cpu,ram
echo "codigo: $?"
```

3. Resultado obtenido:

```text
[2026-12-10 11:33:17] [INFO] chuspapulse v0.1.0 iniciando
[2026-12-10 11:33:17] [INFO] Modo once: ejecutando coleccion unica...
[bateria_collector] Fuente de bateria no disponible en '/sys/class/power_supply/BAT0'.
[2026-12-10 11:33:17] [WARN] temp_collector: No se pudo abrir el archivo de temperatura [/sys/class/thermal/thermal_zone0/temp]
{"metricas":[{"nombre":"cpu.usage","timestamp":1796916797,"unidad":"porcentaje","valor":0.0},{"nombre":"cpu.cores","timestamp":1796916797,"unidad":"cantidad","valor":16.0},{"nombre":"memory.used","timestamp":1796916797,"unidad":"bytes","valor":569389056.0},{"nombre":"net.rx","timestamp":1796916797,"unidad":"bytes","valor":438799434.0},{"nombre":"net.tx","timestamp":1796916797,"unidad":"bytes","valor":4117292.0},{"nombre":"procesos.running","timestamp":1796916797,"unidad":"cantidad","valor":1.0},{"nombre":"procesos.blocked","timestamp":1796916797,"unidad":"cantidad","valor":0.0},{"nombre":"procesos.total","timestamp":1796916797,"unidad":"cantidad","valor":268.0},{"nombre":"loadavg.1","timestamp":1796916797,"unidad":"carga","valor":0.05000000074505806},{"nombre":"loadavg.5","timestamp":1796916797,"unidad":"carga","valor":0.18000000715255737},{"nombre":"loadavg.15","timestamp":1796916797,"unidad":"carga","valor":0.11999999731779099},{"nombre":"uptime.seconds","timestamp":1796916797,"unidad":"segundos","valor":449.0}],"timestamp":1796916797}
[2026-12-10 11:33:17] [INFO] Modo once: completado. Saliendo con codigo 0.
codigo: 0
```

Aunque se pidió `cpu,ram`, también salen datos de red, procesos, carga y tiempo encendido.

### Ejemplo 2: el formato del archivo y el de la opción

**Datos de entrada:** un archivo `otro.toml` con formato `csv` y puerto 9191.

1. Desde la carpeta del proyecto, prepara una carpeta de prueba:

```bash
P="$(pwd)/build/bin/chuspapulse"
mkdir -p /tmp/p1975 && cd /tmp/p1975
printf 'output_format = "csv"\n\n[http]\npuerto = 9191\n' > otro.toml
```

2. Haz una lectura con el formato del archivo:

```bash
$P --config otro.toml --once 2>/dev/null
```

```text
timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb
1796916871,0.00,542.73,0.00,53.85,1006.85,428516.29,4021.25
```

3. Cambia el formato con `--format`:

```bash
$P --config otro.toml --once --format text 2>/dev/null
```

```text
2026-12-10T15:34:31Z
  CPU       : 0.0     %
  RAM       : 542.7 MB/0.0 B    
  Disco     : 53.8 GB/1006.9 GB 
  Red       : 418.5 MB/3.9 MB       
```

La parte `2>/dev/null` oculta los avisos. En esta prueba, el total de RAM apareció como `0.00` en CSV y `0.0 B` en texto.

## Errores frecuentes y consejos prácticos

| Problema | Mensaje | Solución |
|---|---|---|
| Usar `--port` | `Error: argumento desconocido -> --port` | Cambia `puerto` en `pulso.toml` |
| Métrica inválida (`--metrics gpu`) | `Error: metricas desconocidas: gpu` | Usa `cpu`, `ram` o `disk` |
| Intervalo muy bajo (`--interval 50`) | `Error: --interval fuera de rango: 50 ms (permitido: 101 a 3600000 ms)` | Usa un valor del rango |
| Falta el valor (`--interval`) | `Error: falta valor para --interval` | Escribe un número después |
| Archivo inexistente (`--config noexiste.toml`) | `Error: el archivo de configuracion no existe: noexiste.toml` | Revisa el nombre y la carpeta |

![Error al usar la opción inexistente --port](./captura-03-error-opcion.png)

En pantalla se ve el comando con `--port 9090`, el mensaje que indica que la opción es desconocida y el código de salida `1`.

## Navegación del manual

- [Índice del manual](../README.md)
- [Capítulo anterior: primeros pasos y modo once](../02-primeros-pasos-y-modo-once/README.md)
- [Capítulo siguiente: configuración con pulso.toml y variables de entorno](../04-configuracion-con-pulso-toml-y-env/README.md)