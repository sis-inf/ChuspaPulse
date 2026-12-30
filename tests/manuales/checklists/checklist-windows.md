# Checklist Ejecutable: Verificación y Límites Conocidos en Windows (`ChuspaPulse`)

## 1. Objetivo y alcance

### Objetivo
Verificar de forma ejecutable y reproducible la compilación nativa de **ChuspaPulse** en entornos Windows (`WIN32`), el funcionamiento de sus colectores soportados (`collector_cpu.cpp`, `uptime_collector.cpp` y `disk_usage.cpp`), las opciones reales de su CLI (`src/cli/arg_parser.cpp`), el servidor HTTP embebido y el cumplimiento exacto de las limitaciones documentadas en `docs/limites-conocidos.md`.

### Alcance incluido
* **Configuración y compilación CMake en `WIN32` (`src/CMakeLists.txt`):** detección automática de plataforma Windows, enlazado de `Psapi` y generación de `chuspapulse.exe` en `build-win\bin\`.
* **Colector de CPU en Windows (`src/platform/windows/collector_cpu.cpp`):** cálculo de porcentaje de uso de CPU (`cpu.usage`) mediante `GetSystemTimes` y conteo de núcleos lógicos (`cpu.cores`) mediante `GetSystemInfo`.
* **Colector de tiempo activo (`src/platform/windows/uptime_collector.cpp` / `src/collectors/uptime/collector_uptime.cpp`):** medición de tiempo de actividad del sistema (`uptime.seconds`) en Windows mediante `GetTickCount64`.
* **Colector de disco en Windows (`src/collectors/disk/disk_usage.cpp`):** consulta de espacio en disco en Windows mediante `GetDiskFreeSpaceExA`.
* **Interfaz CLI real (`src/cli/arg_parser.cpp`):** verificación de los flags vigentes en `dev` (`--interval`, `--metrics`, `--once`, `--format`, `--config`, `--help` y `--version`).
* **Servidor HTTP local y archivo de configuración (`--config`):** exposición de `/health`, `/metrics` y `/config` configurando `[http]` en archivo `.toml`.
* **Contraste con `docs/limites-conocidos.md`:** comprobación explícita de colectores o funciones no implementadas de forma nativa en Windows (memoria detallada Linux `/proc/meminfo`, red `/proc/net/dev`, sensores térmicos y señales POSIX `SIGHUP`).

### Fuera de alcance
* Modificación de código fuente C++ (`src/platform/windows/*.cpp`, `src/collectors/**/*.cpp`, `src/cli/arg_parser.cpp`, `src/CMakeLists.txt`).
* Ejecución en Linux nativo o contenedores Docker basados en Linux.
* Instalación como servicio de Windows (`sc.exe` / NSSM) o empaquetado MSI/NSIS.

---

## 2. Entorno y precondiciones

* **Sistema operativo:** Windows 10 (versión 21H2 o superior) o Windows 11 (x64).
* **Herramientas de compilación:**
  * **CMake** >= 3.16 (`cmake --version`).
  * **Compilador C++17:** Visual Studio 2019/2022 con carga de trabajo *Desarrollo para el escritorio con C++* (MSVC) o **MinGW-w64** (`g++ --version` con soporte C++17).
  * **Git** para Windows (`git --version`).
* **Herramientas de verificación en terminal (PowerShell):**
  * `curl.exe` (incluido por defecto en Windows 10/11).
  * Permisos de ejecución en PowerShell en la carpeta del proyecto (`C:\...\pulso`).
* **Precondición limpia:** No tener instancias previas de `chuspapulse.exe` ejecutándose ni procesos ocupando el puerto TCP `8085`.

---

## 3. Casos de prueba

### PULSE-CHK-WIN-01 — Configuración del proyecto con CMake en plataforma `WIN32`
* **Tipo:** Válido
* **Escenario:** Generar el árbol de compilación con CMake en Windows y comprobar que selecciona las fuentes de `src/platform/windows/` sin errores de dependencias POSIX.
* **Datos de entrada:**
  * Directorio de salida: `build-win`
  * Comando: `cmake -B build-win -S . -DCMAKE_BUILD_TYPE=Release`
* **Pasos de ejecución:**
  1. Abrir PowerShell en la raíz del repositorio `pulso`.
  2. Eliminar cualquier carpeta previa `build-win` si existe: `Remove-Item -Recurse -Force build-win -ErrorAction SilentlyContinue`.
  3. Ejecutar `cmake -B build-win -S . -DCMAKE_BUILD_TYPE=Release`.
  4. Inspeccionar la salida de configuración en consola.
* **Resultado esperado:** CMake finaliza con código de salida `0` (`-- Configuring done`, `-- Generating done`), detecta el compilador C++17 en `WIN32` y no reporta errores de cabeceras Linux faltantes (`unistd.h`, `sys/sysinfo.h`).

### PULSE-CHK-WIN-02 — Compilación completa del ejecutable `chuspapulse.exe`
* **Tipo:** Válido
* **Escenario:** Compilar el binario principal de ChuspaPulse en Windows y verificar que el ejecutable se genera correctamente dentro de `build-win\bin\`.
* **Datos de entrada:**
  * Comando: `cmake --build build-win --config Release`
* **Pasos de ejecución:**
  1. Tras completar `PULSE-CHK-WIN-01`, ejecutar `cmake --build build-win --config Release`.
  2. Localizar el ejecutable resultante mediante `Get-ChildItem -Path build-win\bin -Filter chuspapulse.exe -Recurse`.
  3. Confirmar que el tamaño del archivo es mayor a 0 bytes.
* **Resultado esperado:** La compilación concluye sin errores de enlazado (`0 Error(s)`) y genera `chuspapulse.exe` en `build-win\bin\Release\chuspapulse.exe` (MSVC) o `build-win\bin\chuspapulse.exe` (MinGW/Ninja).

### PULSE-CHK-WIN-03 — Verificación de opciones CLI `--help` y `--version`
* **Tipo:** Válido
* **Escenario:** Comprobar que `chuspapulse.exe` responde correctamente a los flags informativos documentados en `src/cli/arg_parser.cpp`.
* **Datos de entrada:**
  * Flags: `--help` y `--version`
* **Pasos de ejecución:**
  1. Ejecutar `.\build-win\bin\Release\chuspapulse.exe --help` (o `.\build-win\bin\chuspapulse.exe --help` con MinGW).
  2. Verificar el código de salida con `$LASTEXITCODE` y comprobar que solo liste las opciones soportadas (`--interval`, `--metrics`, `--once`, `--format`, `--config`, `--help`, `--version`).
  3. Ejecutar `.\build-win\bin\Release\chuspapulse.exe --version` y verificar `$LASTEXITCODE`.
* **Resultado esperado:** Ambos comandos imprimen la ayuda y la versión del proyecto en consola sin fallos y retornan `$LASTEXITCODE` igual a `0`.

### PULSE-CHK-WIN-04 — Ejecución única (`--once`) y validación del colector de CPU (`GetSystemTimes` / `GetSystemInfo`)
* **Tipo:** Válido
* **Escenario:** Ejecutar una recolección única en formato JSON (`--once --format json --metrics cpu`) para comprobar que `src/platform/windows/collector_cpu.cpp` reporta `cpu.usage` y `cpu.cores` válidos en Windows.
* **Datos de entrada:**
  * Comando: `.\build-win\bin\Release\chuspapulse.exe --once --format json --metrics cpu`
* **Pasos de ejecución:**
  1. Ejecutar `.\build-win\bin\Release\chuspapulse.exe --once --format json --metrics cpu` en PowerShell.
  2. Capturar la salida JSON y verificar los campos correspondientes a CPU.
  3. Contrastar el valor de núcleos lógicos con `(Get-CimInstance Win32_ComputerSystem).NumberOfLogicalProcessors`.
* **Resultado esperado:** El proceso termina con `$LASTEXITCODE = 0`, `cpu.cores` coincide exactamente con el número de procesadores lógicos de Windows y `cpu.usage` es un número finito dentro del rango `[0.0, 100.0]`.

### PULSE-CHK-WIN-05 — Validación del colector de Uptime (`GetTickCount64` -> `uptime.seconds`) en Windows
* **Tipo:** Válido
* **Escenario:** Verificar que `src/platform/windows/uptime_collector.cpp` y `CollectorUptime` (`src/collectors/uptime/collector_uptime.cpp`) devuelven la métrica `uptime.seconds` de forma coherente con el contador nativo de Windows.
* **Datos de entrada:**
  * Comando: `.\build-win\bin\Release\chuspapulse.exe --once --format json`
* **Pasos de ejecución:**
  1. Ejecutar `.\build-win\bin\Release\chuspapulse.exe --once --format json`.
  2. Obtener el uptime real de Windows en PowerShell mediante `((Get-Date) - (Get-CimInstance Win32_OperatingSystem).LastBootUpTime).TotalSeconds`.
  3. Comparar el valor de `uptime.seconds` reportado por `chuspapulse.exe` con la referencia de PowerShell.
* **Resultado esperado:** La métrica `uptime.seconds` reportada es un entero/decimal positivo mayor que `0` y coincide con el tiempo desde el último arranque de Windows dentro de un margen menor a 5 segundos.

### PULSE-CHK-WIN-06 — Arranque del servidor HTTP local en puerto `8085` mediante archivo `--config`
* **Tipo:** Válido
* **Escenario:** Configurar el puerto HTTP en una copia de `pulso.toml` (`[http] puerto = 8085`), iniciar `chuspapulse.exe --config .\pulso-win.toml` y consultar los endpoints `/health` y `/metrics`.
* **Datos de entrada:**
  * Archivo de configuración: `.\pulso-win.toml` (copia de `pulso.toml` con `puerto = 8085` en la sección `[http]`)
  * Comando de arranque: `.\build-win\bin\Release\chuspapulse.exe --config .\pulso-win.toml`
  * URLs consultadas: `http://127.0.0.1:8085/health` y `http://127.0.0.1:8085/metrics`
* **Pasos de ejecución:**
  1. Copiar la configuración base: `Copy-Item .\pulso.toml .\pulso-win.toml`.
  2. Editar `.\pulso-win.toml` para establecer `puerto = 8085` dentro de `[http]` y guardar.
  3. Iniciar el agente en segundo plano o en otra ventana de PowerShell:
     `Start-Process -FilePath .\build-win\bin\Release\chuspapulse.exe -ArgumentList "--config", ".\pulso-win.toml" -PassThru`
  4. Esperar 2 segundos y ejecutar `curl.exe -i http://127.0.0.1:8085/health` y `curl.exe -i http://127.0.0.1:8085/metrics`.
  5. Detener el proceso de prueba al finalizar (`Stop-Process -Name chuspapulse`).
* **Resultado esperado:** Ambos endpoints responden `HTTP/1.1 200 OK`. `/health` devuelve un cuerpo JSON válido y `/metrics` devuelve texto en formato Prometheus (`Content-Type: text/plain; version=0.0.4`) con las métricas de `cpu` y `disk`, sin `uptime`, que no se guarda en el almacenamiento.

### PULSE-CHK-WIN-07 — Validación del colector de disco soportado (`GetDiskFreeSpaceExA`) y contraste de colectores no disponibles en Windows frente a `docs/limites-conocidos.md` (Caso borde)
* **Tipo:** Borde
* **Escenario:** Comprobar que el colector de disco (`src/collectors/disk/disk_usage.cpp`, implementado con `GetDiskFreeSpaceExA`) funciona correctamente en Windows (`--metrics disk`), mientras que los colectores realmente exclusivos de Linux o no implementados en `WIN32` (`--metrics memory,network`) responden de forma controlada según `docs/limites-conocidos.md`.
* **Datos de entrada:**
  * Comando 1 (soportado en Windows): `.\build-win\bin\Release\chuspapulse.exe --once --format json --metrics disk`
  * Comando 2 (no implementados en Windows): `.\build-win\bin\Release\chuspapulse.exe --once --format json --metrics memory,network`
  * Documento de referencia: `docs/limites-conocidos.md`
* **Pasos de ejecución:**
  1. Ejecutar `.\build-win\bin\Release\chuspapulse.exe --once --format json --metrics disk` y verificar que retorne las métricas válidas de uso de disco obtenidas mediante `GetDiskFreeSpaceExA`.
  2. Revisar en `docs/limites-conocidos.md` los colectores marcados como exclusivos de Linux o pendientes en Windows (`memory` sobre `/proc/meminfo`, `network` sobre `/proc/net/dev`).
  3. Ejecutar `.\build-win\bin\Release\chuspapulse.exe --once --format json --metrics memory,network` y observar la salida JSON o advertencias emitidas en consola sin que el binario aborte.
* **Resultado esperado:** `--metrics disk` retorna valores reales y consistentes de capacidad/uso de disco con `$LASTEXITCODE = 0`; por su parte, `--metrics memory,network` no provoca caída ni *crash* (`Access Violation`) y devuelve valores vacíos/cero o advertencia documentada acorde con `docs/limites-conocidos.md`.

### PULSE-CHK-WIN-08 — Rechazo de argumentos desconocidos y valores inválidos en opciones reales de la CLI (Caso inválido)
* **Tipo:** Inválido
* **Escenario:** Comprobar que `src/cli/arg_parser.cpp` rechaza con código de salida distinto de `0` tanto una opción inexistente (`--puerto-invalido`) como valores inválidos en opciones reales (`--interval -1` y `--format xml`).
* **Datos de entrada:**
  * Entrada 1: `.\build-win\bin\Release\chuspapulse.exe --puerto-invalido 8085`
  * Entrada 2: `.\build-win\bin\Release\chuspapulse.exe --interval -1`
  * Entrada 3: `.\build-win\bin\Release\chuspapulse.exe --format xml`
* **Pasos de ejecución:**
  1. Ejecutar `.\build-win\bin\Release\chuspapulse.exe --puerto-invalido 8085` y registrar mensaje de error y `$LASTEXITCODE`.
  2. Ejecutar `.\build-win\bin\Release\chuspapulse.exe --interval -1` y registrar mensaje de error y `$LASTEXITCODE`.
  3. Ejecutar `.\build-win\bin\Release\chuspapulse.exe --format xml` y registrar mensaje de error y `$LASTEXITCODE`.
* **Resultado esperado:** En los tres casos `chuspapulse.exe` imprime un mensaje descriptivo en `stderr` (`Error: argumento desconocido` para `--puerto-invalido` y mensaje de validación para `--interval -1` y `--format xml`) y finaliza con `$LASTEXITCODE` distinto de `0`.

### PULSE-CHK-WIN-09 — Intento de iniciar servidor HTTP sobre puerto TCP ya ocupado desde `--config` (Caso inválido)
* **Tipo:** Inválido
* **Escenario:** Ocupar previamente el puerto `8085` con una instancia de `chuspapulse.exe --config .\pulso-win.toml` (o listener TCP en PowerShell) e intentar arrancar una segunda instancia apuntando al mismo `.\pulso-win.toml`.
* **Datos de entrada:**
  * Archivo de configuración: `.\pulso-win.toml` con `[http] puerto = 8085`
  * Comando: `.\build-win\bin\Release\chuspapulse.exe --config .\pulso-win.toml`
* **Pasos de ejecución:**
  1. Asegurar que `.\pulso-win.toml` tenga `puerto = 8085` en la sección `[http]` y arrancar una primera instancia:
     `Start-Process -FilePath .\build-win\bin\Release\chuspapulse.exe -ArgumentList "--config", ".\pulso-win.toml"`
  2. En una segunda ventana de PowerShell, ejecutar `.\build-win\bin\Release\chuspapulse.exe --config .\pulso-win.toml`.
  3. Observar el mensaje de error de socket (`Winsock` / `bind`) y el código de salida `$LASTEXITCODE`.
  4. Limpiar procesos y archivo temporal al finalizar (`Stop-Process -Name chuspapulse`, `Remove-Item .\pulso-win.toml`).
* **Resultado esperado:** La segunda instancia detecta que el puerto `8085` ya está en uso, registra un error controlado de enlace de red sin quedar colgada y finaliza con `$LASTEXITCODE` distinto de `0`.

---

## 4. Plantilla de registro de resultados

Copiar esta tabla vacía en el informe de ejecución para registrar los resultados obtenidos en Windows:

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
