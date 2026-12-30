# Capítulo 01: Instalación en Linux, Docker y estado en Windows

## 1. Propósito y qué aprenderás en este capítulo

En este capítulo instalas ChuspaPulse, un programa que mide el uso de CPU, memoria, disco y red de tu equipo. Al terminar sabrás:

- Compilar ChuspaPulse en Linux con CMake.
- Comprobar la versión instalada con `--version`.
- Obtener tu primera lectura del sistema.
- Cómo se construye y ejecuta con Docker.
- Qué funciona hoy en Windows y macOS.

**Requisitos previos:**

- Linux como sistema operativo.
- Compilador de C++ (GCC o Clang con soporte C++17), CMake 3.16 o superior y Git.
- Conexión a internet: la primera compilación descarga dependencias.
- Saber abrir una terminal y copiar y pegar comandos.

> **Cómo se probó este capítulo:** todo lo que dice "probado" se ejecutó en Ubuntu 22.04 dentro de WSL2, con CMake 3.22.1, g++ 11.4.0 y Git 2.34.1, en la rama `dev` del proyecto. Lo que no se pudo ejecutar está marcado como **no probado**.

## 2. Explicación detallada paso a paso

### 2.1 Requisitos por plataforma

| Plataforma | Requisitos |
|---|---|
| Linux (Ubuntu/Debian) | `git`, `cmake` (3.16 o superior) y `g++` |
| Docker | Docker instalado y funcionando |
| Windows | Ver la tabla de la sección 2.5 |

### 2.2 Compilar con CMake en Linux

1. Instala las herramientas (en Ubuntu o Debian):

```bash
sudo apt update && sudo apt install -y git cmake g++
```

2. Descarga el proyecto y entra a su carpeta:

```bash
git clone https://github.com/sis-inf/ChuspaPulse.git
cd ChuspaPulse
```

3. Compila (la primera vez descarga dependencias y tarda unos minutos):

```bash
cmake -S . -B build && cmake --build build
```

4. Cuando termina, el programa queda en `build/bin/chuspapulse`.

![Terminal Linux mostrando el final de la compilación con CMake: mensaje "Build files have been written" y la línea "[100%] Built target chuspapulse"](./captura-01-compilacion.png)

**Qué ves en la captura 1:** primero CMake escribe `Build files have been written to: .../build`. Después aparecen líneas con porcentaje (`[ 53%] Building CXX object ...`) mientras se compila cada archivo. Al final aparecen `[100%] Linking CXX executable ../bin/chuspapulse` y `[100%] Built target chuspapulse`. Esa última línea indica que la compilación terminó bien.

### 2.3 Comprobar la versión

Desde la carpeta `ChuspaPulse`:

```bash
./build/bin/chuspapulse --version
```

Resultado obtenido:

```
chuspapulse v0.1.0 (C++17) - 2026
```

![Terminal mostrando la carpeta de trabajo y el resultado del comando --version: "chuspapulse v0.1.0 (C++17) - 2026"](./captura-02-version.png)

**Qué ves en la captura 2:** la ruta de la carpeta donde estás y, debajo, la línea `chuspapulse v0.1.0 (C++17) - 2026`. Si ves esa línea, el programa está instalado y funciona.

Para ver todas las opciones usa `--help`:

```
Uso:
  chuspapulse [opciones]

Opciones:
  --interval <ms>   Intervalo de muestreo en milisegundos (101 a 3600000)
  --metrics <list>  Metricas a recolectar: cpu,ram,disk
  --once            Ejecutar una sola lectura y salir
  --format <fmt>    Formato de salida con --once: json|csv|prometheus|text
  -h, --help        Mostrar ayuda
  --version         Mostrar version
```

### 2.4 Construir y ejecutar con Docker (no probado)

> **Aviso honesto:** en el equipo donde se escribió este capítulo no había Docker instalado, así que **estos comandos no se ejecutaron** y no se muestran capturas de Docker. Están basados en el `Dockerfile` del proyecto.

El `Dockerfile` construye el programa en dos etapas con Ubuntu 22.04. La imagen final usa un usuario sin privilegios, trabaja en la carpeta `/data`, expone el puerto 8080 y arranca directamente `chuspapulse`. Por eso, los parámetros se escriben justo después del nombre de la imagen.

Desde la carpeta `ChuspaPulse`:

```bash
docker build -t chuspapulse .
docker run --rm chuspapulse --once --format json
```

Para dejarlo funcionando como servicio y entrar por el puerto 8080:

```bash
docker run --rm -p 8080:8080 chuspapulse
```

### 2.5 Soporte en Windows y macOS

| Plataforma | Estado | Qué significa hoy |
|---|---|---|
| Linux (kernel 5.4 o superior) | Soportado | Es la plataforma oficial. Lo descrito en este capítulo se probó en Ubuntu 22.04 sobre WSL2. |
| Windows 10/11 | En desarrollo | El README del proyecto dice que existen colectores de CPU y uptime para Windows, pero el programa principal todavía usa los de Linux. En nuestra compilación solo se compiló el archivo de Linux. **No se probó en Windows nativo.** |
| macOS 12 o superior | No soportado | No hay colectores para macOS. |

**Nota sobre una diferencia en la documentación del proyecto:** el archivo `docs/limites-conocidos.md` menciona Windows 10/11 como plataforma soportada, pero el README principal lo marca como "en desarrollo". Como no pudimos comprobar Windows nativo, esta guía sigue la información más prudente: **en desarrollo**.

**Si usas Windows:** una opción que sí se probó es usar WSL2 con Ubuntu 22.04 y seguir los pasos de Linux de este capítulo.

**Límites conocidos** (según `docs/limites-conocidos.md`): la base de datos es SQLite local (no hay varios equipos ni replicación), el load average no significa lo mismo en Linux y Windows, y no se pueden elegir interfaces de red.

## 3. Ejemplos completos de principio a fin

### Ejemplo 1: una lectura del sistema en formato JSON

**Datos de entrada:** ninguno, solo las opciones `--once` y `--format json`.

1. Abre la terminal en la carpeta `ChuspaPulse`.
2. Ejecuta:

```bash
./build/bin/chuspapulse --once --format json
```

3. Espera un instante: el programa hace una sola lectura y termina.

**Resultado obtenido:**

```
[2026-12-10 10:11:48] [INFO] chuspapulse v0.1.0 iniciando
[2026-12-10 10:11:48] [INFO] Modo once: ejecutando coleccion unica...
[bateria_collector] Fuente de bateria no disponible en '/sys/class/power_supply/BAT0'.
[2026-12-10 10:11:48] [WARN] temp_collector: No se pudo abrir el archivo de temperatura [/sys/class/thermal/thermal_zone0/temp]
{"metricas":[{"nombre":"cpu.usage","timestamp":1796911908,"unidad":"porcentaje","valor":0.0},{"nombre":"cpu.cores","timestamp":1796911908,"unidad":"cantidad","valor":16.0},{"nombre":"memory.used","timestamp":1796911908,"unidad":"bytes","valor":589955072.0},{"nombre":"disk.total","timestamp":1796911908,"unidad":"bytes","valor":1081101176832.0},{"nombre":"disk.used","timestamp":1796911908,"unidad":"bytes","valor":57307877376.0},{"nombre":"disk.free","timestamp":1796911908,"unidad":"bytes","valor":1023793299456.0},{"nombre":"net.rx","timestamp":1796911908,"unidad":"bytes","valor":569085545.0},{"nombre":"net.tx","timestamp":1796911908,"unidad":"bytes","valor":6150714.0},{"nombre":"procesos.running","timestamp":1796911908,"unidad":"cantidad","valor":1.0},{"nombre":"procesos.blocked","timestamp":1796911908,"unidad":"cantidad","valor":0.0},{"nombre":"procesos.total","timestamp":1796911908,"unidad":"cantidad","valor":265.0},{"nombre":"loadavg.1","timestamp":1796911908,"unidad":"carga","valor":0.019999999552965164},{"nombre":"loadavg.5","timestamp":1796911908,"unidad":"carga","valor":0.03999999910593033},{"nombre":"loadavg.15","timestamp":1796911908,"unidad":"carga","valor":0.03999999910593033},{"nombre":"uptime.seconds","timestamp":1796911908,"unidad":"segundos","valor":1732.0}],"timestamp":1796911908}
[2026-12-10 10:11:48] [INFO] Modo once: completado. Saliendo con codigo 0.
```

![Terminal mostrando la primera respuesta exitosa de chuspapulse: dos avisos (batería y temperatura no disponibles), una línea JSON con las métricas y el mensaje final "Saliendo con codigo 0"](./captura-03-primera-respuesta.png)

**Qué ves en la captura 3:** al inicio, mensajes `[INFO]` que indican que el programa arrancó. Luego dos avisos (batería y temperatura no disponibles; ver sección 4). Después, una sola línea larga en JSON con 15 métricas (CPU, memoria, disco, red, procesos, carga y tiempo encendido). Al final, `Modo once: completado. Saliendo con codigo 0`: el código 0 significa que todo salió bien. Los valores cambian en cada lectura y según tu equipo.

### Ejemplo 2: una lectura en formato texto

**Datos de entrada:** las opciones `--once` y `--format text`.

1. En la misma carpeta, ejecuta:

```bash
./build/bin/chuspapulse --once --format text
```

**Resultado obtenido:**

```
[2026-12-10 10:15:25] [INFO] chuspapulse v0.1.0 iniciando
[2026-12-10 10:15:25] [INFO] Modo once: ejecutando coleccion unica...
[bateria_collector] Fuente de bateria no disponible en '/sys/class/power_supply/BAT0'.
[2026-12-10 10:15:25] [WARN] temp_collector: No se pudo abrir el archivo de temperatura [/sys/class/thermal/thermal_zone0/temp]
2026-12-10T14:15:25Z
  CPU       : 0.0     %
  RAM       : 566.6 MB/0.0 B    
  Disco     : 53.4 GB/1006.9 GB 
  Red       : 542.7 MB/5.9 MB       
[2026-12-10 10:15:25] [INFO] Modo once: completado. Saliendo con codigo 0.
```

Cómo leerlo: CPU en porcentaje, RAM en uso, Disco usado/total y Red recibida/enviada. Observaciones reales: la hora de la lectura está en UTC (`Z`) y los mensajes del registro usan la hora local; además, en este equipo el total de RAM apareció como `0.0 B`.

### Ejemplo 3: modo servicio y consulta con curl

**Datos de entrada:** ninguno; el servicio escucha en el puerto 8080.

1. Crea una carpeta aparte para que los archivos del servicio no ensucien el proyecto, y entra:

```bash
mkdir -p ~/prueba-daemon && cd ~/prueba-daemon
```

2. Arranca el servicio en segundo plano y espera 3 segundos:

```bash
~/ChuspaPulse/build/bin/chuspapulse > salida.log 2>&1 &
PID=$!
sleep 3
```

3. Consulta el estado y la versión:

```bash
curl -s http://localhost:8080/health; echo
curl -s http://localhost:8080/version; echo
```

4. Detén el servicio y mira los últimos mensajes:

```bash
kill $PID
sleep 1
tail -5 salida.log
```

**Resultado obtenido:**

```
{"status":"ok","uptime_seconds":3,"version":"0.1.0","hostname":"DESKTOP-GH4PBJF"}
{"version": "0.1.0"}
[2026-12-10 10:19:00] [INFO] Servidor HTTP escuchando en 0.0.0.0:8080
[bateria_collector] Fuente de bateria no disponible en '/sys/class/power_supply/BAT0'.
[2026-12-10 10:19:00] [WARN] temp_collector: No se pudo abrir el archivo de temperatura [/sys/class/thermal/thermal_zone0/temp]
[2026-12-10 10:19:03] [INFO] Senal recibida — iniciando shutdown...
[2026-12-10 10:19:03] [INFO] chuspapulse detenido correctamente.
```

El campo `hostname` muestra el nombre de tu equipo, así que será distinto en el tuyo. Otras direcciones que responde el servicio, según el código del proyecto (no todas se probaron aquí): `/ready`, `/config`, `/alerts`, `/metrics`, `/metrics/history`, `/metrics/prometheus`, `/alerts/history` y `/processes/top`.

## 4. Errores frecuentes y consejos prácticos

| Lo que ves | Por qué pasa | Cómo resolverlo |
|---|---|---|
| `Error: formato no soportado: xml` (y `Formatos validos: json, csv, prometheus, text`) | Escribiste un formato que no existe. | Usa `--format json`, `csv`, `prometheus` o `text`. |
| `Error: --interval fuera de rango: 50 ms (permitido: 101 a 3600000 ms)` | El intervalo de muestreo es demasiado pequeño o demasiado grande. | Usa un valor entre 101 y 3600000 milisegundos. |
| `Error: argumento desconocido -> --opcion-falsa` | Escribiste una opción que el programa no conoce. | Ejecuta `./build/bin/chuspapulse --help` y revisa la lista de opciones. |
| `[WARN] temp_collector: No se pudo abrir el archivo de temperatura` o `Fuente de bateria no disponible` | Tu equipo no tiene sensor de temperatura o batería accesibles (por ejemplo en WSL o en servidores). | No es un error grave: el programa sigue y termina con código 0. |
| En `--format text`, la RAM aparece como `566.6 MB/0.0 B` | En las pruebas de este capítulo, el total de RAM se mostró como `0.0 B`. | Para ver el uso de memoria usa `--format json` y revisa `memory.used`. |

Los tres primeros errores terminan con código de salida 1 (se comprobó con `echo $?`).

**Consejos:**

- Ejecuta siempre `./build/bin/chuspapulse` desde la carpeta `ChuspaPulse`.
- La primera compilación necesita internet.
- Si algo falla, copia el mensaje completo antes de pedir ayuda.

## 5. Navegación del manual

- Índice del manual: [../README.md](../README.md)
- Capítulo anterior: [Índice (../README.md)](../README.md)
- Capítulo siguiente: [02 - Primeros pasos y modo once](../02-primeros-pasos-y-modo-once/README.md)