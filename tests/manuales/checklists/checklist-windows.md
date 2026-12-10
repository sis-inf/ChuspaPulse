# Checklist Ejecutable de Verificación y Límites en Windows (`ChuspaPulse`)

## 1. Objetivo y alcance

### Objetivo
Verificar el comportamiento real de **ChuspaPulse** en entornos Microsoft Windows (`WIN32`) sobre la rama `dev` (commit `35b82c0`), validando la configuración y compilación con CMake (`src/CMakeLists.txt`), los colectores nativos implementados en `src/platform/windows/` (`collector_cpu.cpp` y `uptime_collector.cpp`), la ejecución CLI (`--help`, `--version`, `--once`), el servidor HTTP local y la documentación clara de brechas frente a `docs/limites-conocidos.md`.

### Alcance incluido
* **Configuración y compilación CMake en `WIN32` (`CMakeLists.txt` y `src/CMakeLists.txt`):** exclusión de fuentes Linux-only (`platform/linux/collector_cpu.cpp`, `collectors/cpu/cpu_usage.cpp`, `collectors/network/network_io.cpp`), inclusión de `platform/windows/collector_cpu.cpp` y `platform/windows/uptime_collector.cpp`, enlazado con `Psapi` y compilación en C++17 (`/W4` en MSVC o `-Wall -Wextra -Wpedantic -O2` en MinGW).
* **Interfaz CLI:** ejecución de `--help`, `--version`, `--once` y manejo de argumentos/puertos inválidos en `chuspapulse.exe`.
* **Colectores soportados en Windows:** validación de `CollectorCPUWindows` (`cpu.usage` mediante `GetSystemTimes` con intervalo de 120 ms y `cpu.cores` mediante `GetSystemInfo`) y `getUptimeWindows()` (`GetTickCount64()` desglosado en `days`, `hours`, `minutes`, `seconds`), además de `disk_usage.cpp` (ruta Win32).
* **Servidor HTTP local:** arranque en `127.0.0.1` y respuesta de endpoints locales (`/health`, `/metrics`) bajo Winsock/Windows.
* **Colectores no disponibles y límites conocidos:** comportamiento del agente frente a colectores sin implementación nativa completa en `src/platform/windows/` (`collector_network.hpp` sin `.cpp`, ausência de `/proc/loadavg` nativo documentada en `docs/limites-conocidos.md`, memoria, temperatura, batería y procesos).

### Fuera de alcance
* Modificación de código fuente C++ (`src/*.cpp`, `src/*.hpp`) o reglas de `CMakeLists.txt`.
* Ejecución de suites unitarias automatizadas con CTest/GoogleTest (`BUILD_TESTS`).
* Despliegue en contenedores Docker, Kubernetes o como servicio de Windows.
* Colectores exclusivos de Linux (`/proc`, `/sys`).

---

## 2. Entorno y precondiciones

* **Sistema operativo:** Windows 10 (x64, build 19045 o superior) o Windows 11 (x64).
* **Herramientas obligatorias en `PATH`:**
  * `CMake` >= 3.16.
  * Compilador compatible con **C++17**: MSVC (Visual Studio 2019/2022 Build Tools) o MinGW-w64 (`g++` >= 9.0).
  * `Git` y `curl.exe` (incluido nativamente en Windows 10/11).
* **Repositorio:** Clon limpio de `sis-inf/ChuspaPulse` posicionado en la rama `dev` actualizada (commit `35b82c0` o posterior).
* **Red local:** Puertos TCP locales libres (`8080` y `8085`) en `127.0.0.1` sin bloqueo de Windows Defender Firewall.
* **Permisos:** Usuario estándar con acceso a APIs Win32 (`GetSystemTimes`, `GetSystemInfo`, `GetTickCount64`, `Psapi`).

---

## 3. Casos de prueba

### PULSE-CHK-WIN-01 — Configuración CMake en plataforma WIN32
* **Tipo:** Válido
* **Escenario:** Configurar el árbol de compilación desde cero en Windows para verificar que `src/CMakeLists.txt` detecta `WIN32`, excluye las fuentes Linux-only y enlaza `Psapi` junto con los colectores de `src/platform/windows/`.
* **Datos de entrada:**
  * Directorio de compilación: `build-win`
  * Comando: `cmake -S . -B build-win`
* **Pasos de ejecución:**
  1. Abrir PowerShell en la raíz del repositorio `ChuspaPulse`.
  2. Eliminar cualquier directorio previo: `Remove-Item -Recurse -Force build-win -ErrorAction SilentlyContinue`.
  3. Ejecutar `cmake -S . -B build-win`.
  4. Revisar la salida estándar de CMake verificando la detección de compilador C++17 y la resolución de dependencias (`httplib`, `nlohmann_json`, `tomlplusplus`, `SQLiteCpp`, `sqlite3`, `Psapi`).
* **Resultado esperado:** CMake finaliza la generación de archivos de construcción en `build-win` con código de salida `0` y sin errores de dependencias ni referencias a fuentes Linux-only (`/proc`).

### PULSE-CHK-WIN-02 — Compilación C++17 del ejecutable `chuspapulse.exe` en Windows
* **Tipo:** Válido
* **Escenario:** Compilar el target `chuspapulse` en Windows para validar que `src/platform/windows/collector_cpu.cpp`, `src/platform/windows/uptime_collector.cpp` y los colectores multiplataforma compilan bajo C++17 y enlazan con `Psapi`.
* **Datos de entrada:**
  * Comando: `cmake --build build-win --config Release`
* **Pasos de ejecución:**
  1. Partiendo de `PULSE-CHK-WIN-01`, ejecutar `cmake --build build-win --config Release`.
  2. Observar la compilación de `platform/windows/collector_cpu.cpp` y `platform/windows/uptime_collector.cpp` sin errores de macros Win32 (`WIN32_LEAN_AND_MEAN`).
  3. Comprobar la existencia del binario en `.\build-win\src\chuspapulse.exe` o `.\build-win\src\Release\chuspapulse.exe` (según generador MinGW o MSVC).
* **Resultado esperado:** La compilación finaliza con código `0` sin errores de sintaxis ni símbolos sin resolver (`unresolved external symbol`), generando el ejecutable `chuspapulse.exe`. *(Si algún colector legacy incluido en `target_sources` falla al enlazar en Windows, registrar el error exacto de compilación y marcar los casos dependientes como `Bloqueado`).*

### PULSE-CHK-WIN-03 — Ejecución CLI con flag `--help`
* **Tipo:** Válido
* **Escenario:** Invocar `chuspapulse.exe --help` en Windows para verificar la salida de ayuda y código de retorno limpio.
* **Datos de entrada:**
  * Comando: `.\build-win\src\chuspapulse.exe --help` (ajustar a `.\build-win\src\Release\chuspapulse.exe --help` si se compiló con MSVC).
* **Pasos de ejecución:**
  1. Ejecutar el comando con `--help` desde PowerShell en la raíz del proyecto.
  2. Verificar el texto mostrado en `stdout`.
  3. Consultar `$LASTEXITCODE`.
* **Resultado esperado:** Imprime la ayuda de uso con las opciones soportadas (`--help`, `--version`, `--once`, configuración de puerto) y retorna `$LASTEXITCODE` igual a `0`.

### PULSE-CHK-WIN-04 — Ejecución CLI con flag `--version`
* **Tipo:** Válido
* **Escenario:** Consultar la versión del binario compilado en Windows.
* **Datos de entrada:**
  * Comando: `.\build-win\src\chuspapulse.exe --version`
* **Pasos de ejecución:**
  1. Ejecutar `.\build-win\src\chuspapulse.exe --version` en PowerShell.
  2. Revisar la cadena de versión impresa en `stdout` y el valor de `$LASTEXITCODE`.
* **Resultado esperado:** Muestra el nombre del agente y la versión semántica vigente sin mensajes de error en `stderr`, finalizando con `$LASTEXITCODE` igual a `0`.

### PULSE-CHK-WIN-05 — Ejecución única (`--once`) y validación de CPU (`cpu.usage`, `cpu.cores`) y Uptime en Windows
* **Tipo:** Válido
* **Escenario:** Ejecutar una recolección única en Windows para verificar las métricas reales entregadas por `CollectorCPUWindows` (`GetSystemTimes` + `GetSystemInfo`) y `getUptimeWindows()` (`GetTickCount64()`).
* **Datos de entrada:**
  * Comando: `.\build-win\src\chuspapulse.exe --once`
* **Pasos de ejecución:**
  1. Ejecutar `.\build-win\src\chuspapulse.exe --once` y capturar la salida completa.
  2. Verificar los valores reportados para `cpu.usage`, `cpu.cores` y `uptime`.
  3. Contrastar `cpu.cores` con `$env:NUMBER_OF_PROCESSORS`, `cpu.usage` con el Administrador de tareas de Windows y el uptime con `((Get-Date) - (Get-CimInstance Win32_OperatingSystem).LastBootUpTime).TotalSeconds`.
* **Resultado esperado:** `cpu.usage` es un valor numérico en `[0.0, 100.0]`, `cpu.cores` coincide exactamente con los procesadores lógicos del equipo Windows y el uptime calculado desde `GetTickCount64()` coincide con el tiempo de encendido real del host, terminando con código `0`.

### PULSE-CHK-WIN-06 — Arranque y consulta del servidor HTTP local en Windows (`/health` y `/metrics`)
* **Tipo:** Válido
* **Escenario:** Levantar el servidor HTTP embebido (`httplib`) en Windows y consultar sus endpoints locales para validar exposición de métricas soportadas.
* **Datos de entrada:**
  * Comando servidor: `.\build-win\src\chuspapulse.exe --port 8080`
  * Peticiones cliente: `curl.exe -i http://127.0.0.1:8080/health` y `curl.exe -i http://127.0.0.1:8080/metrics`
* **Pasos de ejecución:**
  1. Iniciar ChuspaPulse escuchando en `127.0.0.1:8080` en una primera ventana de PowerShell.
  2. En una segunda ventana de PowerShell, ejecutar `curl.exe -i http://127.0.0.1:8080/health` y `curl.exe -i http://127.0.0.1:8080/metrics`.
  3. Detener el servidor con `Ctrl + C`.
* **Resultado esperado:** Ambos endpoints responden con `HTTP/1.1 200 OK` y cuerpo válido exponiendo las métricas de CPU y uptime disponibles en Windows, sin fallos de Winsock ni cierres abruptos.

### PULSE-CHK-WIN-07 — Registro claro de colectores no disponibles y límites conocidos en Windows (Caso borde)
* **Tipo:** Borde
* **Escenario:** Verificar cómo responde el agente y cómo contrasta frente a `docs/limites-conocidos.md` los colectores sin implementación completa en `src/platform/windows/` (red, load average sin `/proc/loadavg`, memoria, temperatura, batería y procesos).
* **Datos de entrada:**
  * Comando: `.\build-win\src\chuspapulse.exe --once`
  * Archivo de contraste: `docs/limites-conocidos.md`
* **Pasos de ejecución:**
  1. Ejecutar `.\build-win\src\chuspapulse.exe --once` y examinar cada bloque de métricas emitido.
  2. Identificar qué métricas presentes en Linux aparecen omitidas, en `0`, con valores de respaldo o marcadas como no disponibles en Windows (en especial `loadavg` y colectores de red/temperatura/batería).
  3. Contrastar las brechas observadas con lo declarado en `docs/limites-conocidos.md`.
* **Resultado esperado:** El programa no sufre *crash* ni excepciones no controladas por la falta de fuentes `/proc` en Windows; las métricas no disponibles quedan identificadas de forma controlada y coinciden con las restricciones documentadas en `docs/limites-conocidos.md`.

### PULSE-CHK-WIN-08 — Argumento CLI inexistente y puerto inválido en Windows (Caso inválido)
* **Tipo:** Inválido
* **Escenario:** Verificar la validación de entrada del parser CLI en Windows ante flags desconocidos o puertos fuera de rango.
* **Datos de entrada:**
  * Entrada 1: `.\build-win\src\chuspapulse.exe --flag-inexistente`
  * Entrada 2: `.\build-win\src\chuspapulse.exe --port -1`
* **Pasos de ejecución:**
  1. Ejecutar `.\build-win\src\chuspapulse.exe --flag-inexistente` y capturar `stderr` y `$LASTEXITCODE`.
  2. Ejecutar `.\build-win\src\chuspapulse.exe --port -1` y capturar `stderr` y `$LASTEXITCODE`.
* **Resultado esperado:** En ambos casos el programa rechaza los argumentos inválidos mostrando un mensaje descriptivo en consola, sin diálogos de error crítico de Windows ni fallos de memoria, retornando `$LASTEXITCODE` distinto de `0`.

### PULSE-CHK-WIN-09 — Puerto HTTP ocupado en Windows (Caso borde)
* **Tipo:** Borde
* **Escenario:** Intentar iniciar el servidor HTTP local en un puerto TCP ya ocupado en `127.0.0.1`.
* **Datos de entrada:**
  * Proceso ocupante: `python -m http.server 8085` (o listener TCP en `127.0.0.1:8085`).
  * Comando probado: `.\build-win\src\chuspapulse.exe --port 8085`
* **Pasos de ejecución:**
  1. Levantar un listener temporal en `127.0.0.1:8085` en una terminal secundaria.
  2. Ejecutar `.\build-win\src\chuspapulse.exe --port 8085` en la terminal principal.
  3. Verificar el mensaje de error y código de salida; detener el listener auxiliar al terminar.
* **Resultado esperado:** ChuspaPulse detecta el conflicto de puerto en Windows, informa el error de enlace de socket de manera legible y finaliza ordenadamente con `$LASTEXITCODE` distinto de `0`.

---

## 4. Plantilla de registro de resultados

Copia esta tabla vacía en `tests/reportes/ejecucion-checklist-windows.md` para documentar la ejecución:

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| :--- | :--- | :--- | :--- | :--- |
| PULSE-CHK-WIN-01 | | | | |
| PULSE-CHK-WIN-02 | | | | |
| PULSE-CHK-WIN-03 | | | | |
| PULSE-CHK-WIN-04 | | | | |
| PULSE-CHK-WIN-05 | | | | |
| PULSE-CHK-WIN-06 | | | | |
| PULSE-CHK-WIN-07 | | | | |
| PULSE-CHK-WIN-08 | | | | |
| PULSE-CHK-WIN-09 | | | | |