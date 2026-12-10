# Plan de Pruebas Manuales: Manejo de Señales y Apagado Limpio (`ChuspaPulse`)

## 1. Objetivo y alcance

### Objetivo
Verificar el comportamiento real de **ChuspaPulse** ante señales del sistema operativo (`SIGINT`, `SIGTERM`, `SIGHUP` y señales no manejadas/inválidas) gestionadas por `src/utils/signal_handler.cpp` y el bucle principal de `src/main.cpp`, asegurando la detención ordenada del servidor HTTP (`httplib`) y del `Sampler`, la liberación inmediata del puerto TCP y la integridad de la base de datos SQLite (`WAL` / `PRAGMA integrity_check;`).

### Alcance incluido
* **Manejador de señales (`src/utils/signal_handler.cpp`):** registro de handlers POSIX para `SIGINT`, `SIGTERM` y `SIGHUP`, activación de banderas atómicas de parada (`std::atomic`) y de recarga de configuración.
* **Bucle principal (`src/main.cpp`):** interrupción limpia del ciclo de muestreo (`Sampler`), cierre controlado del servidor HTTP embebido y volcado/cierre ordenado de conexiones SQLite.
* **Recarga en caliente (`SIGHUP`):** relectura de parámetros de configuración (`pulso.toml` / variables de entorno) sin detener el proceso ni interrumpir el servicio HTTP.
* **Integridad de almacenamiento (`SQLite`):** verificación post-apagado mediante `sqlite3` con `PRAGMA integrity_check;` y ausencia de archivos residuales corruptos (`-wal`, `-shm` bloqueados).
* **Liberación de red:** disponibilidad inmediata del puerto TCP tras la finalización del proceso.

### Fuera de alcance
* Modificación de código fuente C++ (`src/utils/signal_handler.cpp`, `src/main.cpp`, `src/storage/*`).
* Ejecución nativa en Windows (`WIN32`), donde `SIGHUP` y `kill -TERM` POSIX no aplican de forma equivalente.
* Pruebas automatizadas en CI/CD con GoogleTest o sanitizadores (ASan/Valgrind).
* Gestión de ciclo de vida mediante `systemd`, `supervisord` o `docker stop` (cubiertos en suites de despliegue).

---

## 2. Entorno y precondiciones

* **Sistema operativo:** Linux (Ubuntu 22.04/24.04, Debian 12 o WSL2 con distribución Linux) o contenedor construido a partir del `Dockerfile` oficial de `ChuspaPulse`.
* **Binario compilado:** Ejecutable `chuspapulse` compilado con CMake en modo Release o Debug (ej. `./build/src/chuspapulse`).
* **Herramientas instaladas en `PATH`:**
  * `curl` (para verificación de endpoints `/health` y `/metrics`).
  * `sqlite3` CLI (para ejecutar `PRAGMA integrity_check;` y consultar registros).
  * `ss` o `lsof` / `netstat` (para verificar la liberación del puerto TCP).
  * Utilidades estándar POSIX: `kill`, `ps`, `pgrep`.
* **Archivos de trabajo:**
  * Archivo de configuración válido `./pulso.toml` configurado con las claves reales del proyecto:
    * `[http] puerto = 8080`
    * `[storage] ruta_db = "test_signals.db"`
    * `[sampler] intervalo_segundos = 1`
* **Precondición limpia:** Antes de iniciar la suite, asegurarse de que no existan instancias previas de `chuspapulse` en ejecución ni archivos `./test_signals.db*` residuales.

---

## 3. Casos de prueba

### PULSE-SIG-01 — Apagado limpio mediante `SIGINT` (`Ctrl + C`)
* **Tipo:** Válido
* **Escenario:** Iniciar `chuspapulse` en primer plano con servidor HTTP y sampler activos mediante `--config ./pulso.toml`, enviar interrupción de teclado `Ctrl + C` (`SIGINT`) y comprobar cierre ordenado con código de salida `0`.
* **Datos de entrada:**
  * Configuración en `./pulso.toml`: `[http] puerto = 8080`, `[storage] ruta_db = "test_signals.db"`, `[sampler] intervalo_segundos = 1`
  * Comando de inicio: `./build/src/chuspapulse --config ./pulso.toml`
  * Señal enviada: `SIGINT` (combinación de teclas `Ctrl + C` en la terminal activa).
* **Pasos de ejecución:**
  1. Eliminar cualquier base de datos previa: `rm -f ./test_signals.db ./test_signals.db-wal ./test_signals.db-shm`.
  2. Ejecutar `./build/src/chuspapulse --config ./pulso.toml` en primer plano y esperar 3 segundos para que el sampler escriba métricas.
  3. Verificar en otra terminal que responde `curl -s -o /dev/null -w "%{http_code}\n" http://127.0.0.1:8080/health` con `200`.
  4. Presionar `Ctrl + C` en la terminal donde corre `chuspapulse`.
  5. Inspeccionar los logs de cierre y ejecutar `echo $?`.
* **Resultado esperado:** El agente registra la recepción de `SIGINT`, detiene el sampler y el servidor HTTP sin mensajes de error ni *segmentation fault*, y termina retornando código de salida `0`.

### PULSE-SIG-02 — Apagado limpio mediante `kill -TERM` (`SIGTERM`)
* **Tipo:** Válido
* **Escenario:** Ejecutar `chuspapulse --config ./pulso.toml` en segundo plano, enviar señal de terminación estándar `SIGTERM` mediante `kill -TERM <PID>` y verificar cierre limpio.
* **Datos de entrada:**
  * Comando de inicio: `./build/src/chuspapulse --config ./pulso.toml > ./pulse_sigterm.log 2>&1 &`
  * Señal enviada: `kill -TERM $PID`
* **Pasos de ejecución:**
  1. Iniciar el proceso en segundo plano y capturar su identificador con `PID=$!`.
  2. Esperar 3 segundos y confirmar con `kill -0 $PID` que el proceso está activo.
  3. Ejecutar `kill -TERM $PID` y esperar su finalización con `wait $PID; echo "EXIT_CODE=$?"`.
  4. Revisar el contenido de `./pulse_sigterm.log`.
* **Resultado esperado:** El proceso finaliza ordenadamente en menos de 2 segundos tras recibir `SIGTERM`, registra el apagado limpio en `./pulse_sigterm.log` y retorna `EXIT_CODE=0`.

### PULSE-SIG-03 — Liberación inmediata del puerto HTTP tras `SIGINT` / `SIGTERM`
* **Tipo:** Válido
* **Escenario:** Comprobar que el socket TCP del servidor HTTP configurado en `[http] puerto = 8080` se cierra correctamente durante el apagado y permite reiniciar `chuspapulse` inmediatamente sin error `Address already in use`.
* **Datos de entrada:**
  * Puerto configurado en `./pulso.toml`: `[http] puerto = 8080`
  * Comandos de verificación: `ss -tlnp | grep :8080` y reinicio inmediato de `./build/src/chuspapulse --config ./pulso.toml`
* **Pasos de ejecución:**
  1. Iniciar `./build/src/chuspapulse --config ./pulso.toml` escuchando en el puerto `8080` y confirmar con `ss -tlnp | grep :8080` que el puerto está en estado `LISTEN`.
  2. Detener el agente enviando `kill -TERM $PID` y esperar a que termine.
  3. Ejecutar inmediatamente `ss -tlnp | grep :8080`.
  4. Volver a iniciar `./build/src/chuspapulse --config ./pulso.toml` en menos de 1 segundo y consultar `curl -i http://127.0.0.1:8080/health`.
* **Resultado esperado:** Tras el apagado no queda ningún socket en `LISTEN` ni bloqueo en `:8080`, y la segunda instancia arranca al instante respondiendo `HTTP/1.1 200 OK` sin fallos de `bind()`.

### PULSE-SIG-04 — Integridad de SQLite (`PRAGMA integrity_check;`) tras apagado en medio de escrituras
* **Tipo:** Válido
* **Escenario:** Detener el agente con `SIGTERM` mientras el sampler realiza inserciones periódicas activas en `test_signals.db` (`[storage] ruta_db = "test_signals.db"`) y verificar que la base de datos mantiene consistencia estructural completa.
* **Datos de entrada:**
  * Comando de inicio con muestreo rápido (en milisegundos): `./build/src/chuspapulse --config ./pulso.toml --interval 200`
  * Base de datos configurada en `pulso.toml`: `./test_signals.db`
  * Comando de verificación: `sqlite3 ./test_signals.db "PRAGMA integrity_check;"`
* **Pasos de ejecución:**
  1. Iniciar `./build/src/chuspapulse --config ./pulso.toml --interval 200` (200 ms) escribiendo en `./test_signals.db`.
  2. Dejar correr durante 5 segundos para acumular múltiples muestras en SQLite.
  3. Enviar `kill -TERM $PID` y esperar a que el proceso finalice completamente.
  4. Ejecutar `sqlite3 ./test_signals.db "PRAGMA integrity_check;"` y `sqlite3 ./test_signals.db "SELECT COUNT(*) FROM metricas;"` (o tabla de métricas vigente).
* **Resultado esperado:** El comando `PRAGMA integrity_check;` devuelve exactamente `ok`, no quedan archivos `-wal` corruptos ni bloqueos de base de datos (`database is locked`), y los registros almacenados son legibles.

### PULSE-SIG-05 — Recarga de configuración sin caída del servicio mediante `SIGHUP`
* **Tipo:** Válido
* **Escenario:** Modificar `[sampler] intervalo_segundos` en `pulso.toml` mientras `chuspapulse` está en ejecución y enviar `kill -HUP <PID>` para validar la recarga sin interrumpir el proceso ni cambiar su `PID`.
* **Datos de entrada:**
  * Archivo modificado: `./pulso.toml` (cambiar `intervalo_segundos = 1` a `intervalo_segundos = 2` dentro de la sección `[sampler]`)
  * Comando de inicio: `./build/src/chuspapulse --config ./pulso.toml`
  * Señal enviada: `kill -HUP $PID`
* **Pasos de ejecución:**
  1. Iniciar `./build/src/chuspapulse --config ./pulso.toml` y anotar su `PID`.
  2. Editar `./pulso.toml` cambiando `intervalo_segundos = 2` en `[sampler]` y guardar cambios.
  3. Ejecutar `kill -HUP $PID`.
  4. Verificar que el mismo `PID` sigue activo (`ps -p $PID`), revisar los logs de recarga y consultar `curl -i http://127.0.0.1:8080/health` y `/config`.
* **Resultado esperado:** El agente captura `SIGHUP` sin terminar (`PID` sin cambios), registra la recarga de configuración en los logs, aplica el nuevo `intervalo_segundos` y mantiene el servidor HTTP disponible (`200 OK`).

### PULSE-SIG-06 — Múltiples señales `SIGINT` / `SIGTERM` consecutivas rápidas (Caso borde)
* **Tipo:** Borde
* **Escenario:** Enviar dos señales de terminación seguidas (`SIGTERM` seguido inmediatamente de `SIGINT` o doble `Ctrl + C`) durante la secuencia de cierre para verificar idempotencia del `signal_handler`.
* **Datos de entrada:**
  * Comando de inicio: `./build/src/chuspapulse --config ./pulso.toml`
  * Señales: `kill -TERM $PID; kill -INT $PID`
* **Pasos de ejecución:**
  1. Iniciar `./build/src/chuspapulse --config ./pulso.toml` y esperar 2 segundos.
  2. Ejecutar en la misma línea `kill -TERM $PID; kill -INT $PID`.
  3. Esperar la finalización del proceso y comprobar código de salida (`$?`) y `sqlite3 ./test_signals.db "PRAGMA integrity_check;"`.
* **Resultado esperado:** El manejador de señales procesa la bandera de apagado de forma atómica e idempotente sin condiciones de carrera, doble liberación de recursos ni *core dump*, retornando código `0` y `ok` en SQLite.

### PULSE-SIG-07 — Apagado limpio bajo peticiones HTTP concurrentes activas (Caso borde)
* **Tipo:** Borde
* **Escenario:** Enviar `SIGTERM` mientras un cliente realiza consultas repetidas a `/metrics` para comprobar que el servidor HTTP drena o cierra las conexiones sin bloquear indefinidamente el apagado.
* **Datos de entrada:**
  * Comando de inicio: `./build/src/chuspapulse --config ./pulso.toml`
  * Bucle cliente: `for i in $(seq 1 50); do curl -s http://127.0.0.1:8080/metrics > /dev/null; done &`
  * Señal: `kill -TERM $PID`
* **Pasos de ejecución:**
  1. Iniciar `./build/src/chuspapulse --config ./pulso.toml` escuchando en el puerto `8080` configurado en `pulso.toml`.
  2. Lanzar el bucle de 50 peticiones `curl` en segundo plano.
  3. Mientras las peticiones están en curso, enviar `kill -TERM $PID` y medir el tiempo hasta que el proceso finaliza.
  4. Verificar código de salida y `PRAGMA integrity_check;`.
* **Resultado esperado:** `chuspapulse` finaliza limpiamente en un tiempo acotado (< 5 segundos) sin quedar colgado en estado `Z` (zombie) ni `D`, devolviendo código `0` y manteniendo íntegra la base de datos SQLite.

### PULSE-SIG-08 — `SIGHUP` con archivo de configuración `pulso.toml` sintácticamente inválido (Caso inválido)
* **Tipo:** Inválido
* **Escenario:** Corromper intencionalmente la sintaxis de `pulso.toml` mientras el agente está corriendo y enviar `SIGHUP` para verificar que el sistema no sufre caída abrupta ante configuración inválida.
* **Datos de entrada:**
  * Contenido inválido en `./pulso.toml`: `puerto = "no_es_un_numero" [[[syntax_error`
  * Señal: `kill -HUP $PID`
* **Pasos de ejecución:**
  1. Iniciar `./build/src/chuspapulse --config ./pulso.toml` con un `./pulso.toml` válido y verificar que responde `200 OK` en `/health`.
  2. Sobrescribir `./pulso.toml` con sintaxis TOML inválida (`[[[syntax_error`).
  3. Ejecutar `kill -HUP $PID`.
  4. Revisar logs de error y comprobar si el proceso continúa operativo (`ps -p $PID` y `curl -i http://127.0.0.1:8080/health`).
* **Resultado esperado:** El agente captura el error de parseo TOML al procesar `SIGHUP`, registra un mensaje de error claro en consola/logs y conserva la configuración anterior válida sin abortar ni generar *segmentation fault*.

### PULSE-SIG-09 — Envío de señal no soportada/inválida con `kill` (Caso inválido)
* **Tipo:** Inválido
* **Escenario:** Intentar enviar una señal inexistente mediante el comando `kill` hacia el `PID` del agente para verificar el rechazo del sistema/shell sin afectar al proceso.
* **Datos de entrada:**
  * Comando: `kill -SIGNOEXISTE $PID`
* **Pasos de ejecución:**
  1. Con `./build/src/chuspapulse --config ./pulso.toml` activo en el puerto `8080`, ejecutar `kill -SIGNOEXISTE $PID`.
  2. Verificar el mensaje de error en `stderr` y el código de salida del comando `kill`.
  3. Confirmar con `ps -p $PID` y `curl -s http://127.0.0.1:8080/health` que `chuspapulse` sigue funcionando intacto.
* **Resultado esperado:** El comando `kill` rechaza el nombre de señal inválido con código distinto de `0` (`invalid signal specification`), y el proceso `chuspapulse` continúa ejecutándose sin interrupciones.

---

## 4. Plantilla de registro de resultados

Copiar esta tabla vacía en `tests/reportes/ejecucion-senales-y-apagado-limpio.md` para documentar la ejecución:

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| :--- | :--- | :--- | :--- | :--- |
| PULSE-SIG-01 | | | | |
| PULSE-SIG-02 | | | | |
| PULSE-SIG-03 | | | | |
| PULSE-SIG-04 | | | | |
| PULSE-SIG-05 | | | | |
| PULSE-SIG-06 | | | | |
| PULSE-SIG-07 | | | | |
| PULSE-SIG-08 | | | | |
| PULSE-SIG-09 | | | | |