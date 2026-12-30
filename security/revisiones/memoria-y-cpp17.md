# Auditoría de memoria y concurrencia en C++17

## 1. Objetivo y alcance

Esta revisión evalúa el comportamiento multihilo y el manejo de memoria de
ChuspaPulse sobre la rama `dev` (commit `35b82c0`). El agente declara tres
contextos de ejecución: el hilo principal, el hilo del sampler y el manejador de
señales; a ellos se suma el servidor HTTP de `cpp-httplib`, que atiende las
peticiones en un pool de hilos de trabajo.

Archivos revisados en detalle:

- `src/main.cpp`
- `src/sampler/sampler.cpp`
- `src/storage/storage.cpp`
- `src/utils/signal_handler.cpp`

Archivos de apoyo consultados para verificar los contratos y los accesos
compartidos:

- `src/sampler/sampler.hpp`
- `src/storage/storage.hpp`
- `src/alertas/gestor_alertas.cpp`
- `src/alertas/gestor_alertas.hpp`
- `src/alertas/alerta_umbral.hpp`
- `src/config/config.hpp`
- `src/http/handler_config.cpp`
- `src/http/handler_alerts.cpp`
- `src/http/handler_alerts_history.cpp`
- `src/http/handler_history.cpp`
- `src/http/handler_metrics.cpp`
- `src/http/handler_prometheus.cpp`
- `src/cli/arg_parser.cpp`
- `src/utils/logging/logger.cpp`
- `cmake/Dependencies.cmake` (fija `SQLiteCpp` en `3.3.1`).

La revisión es estática y se apoya en el modelo de memoria de C++17, en las
reglas de señales de POSIX y en el contrato de thread-safety de `SQLiteCpp`
3.3.1. Las comprobaciones dinámicas propuestas se indican en la sección 5.

### 1.1 Escala de severidad

| Nivel | Criterio |
|---|---|
| **Crítico** | Comportamiento indefinido o corrupción de estado en el flujo normal de ejecución. |
| **Alto** | Carrera de datos probable, pérdida de datos o caída del proceso bajo condiciones reales. |
| **Medio** | Debilidad de diseño, consistencia o portabilidad que puede derivar en fallos. |
| **Bajo** | Riesgo acotado, de endurecimiento o de mantenimiento. |

## 2. Modelo de ejecución y estado compartido

### 2.1 Hilos y responsabilidades

| Contexto | Creación | Responsabilidad |
|---|---|---|
| Hilo principal | `main()` en `src/main.cpp:334` | Carga la configuración, construye `Storage`, `GestorAlertas` y `Sampler`, registra rutas y atiende `SIGHUP` en el bucle de `src/main.cpp:576-611`. |
| Hilo sampler | `Sampler::iniciar()` en `src/sampler/sampler.cpp:34` | Ejecuta los colectores, llama a `Storage::save()` y al callback que evalúa `GestorAlertas`. |
| Hilo HTTP | `std::thread http_thread` en `src/main.cpp:568` | Ejecuta `httplib::Server::listen()`; `cpp-httplib` v0.15.3 reparte las peticiones en su pool interno de hilos. |
| Contexto de señal | `std::signal()` en `src/utils/signal_handler.cpp:30-36` | Ejecuta `handler()` o `reloadHandler()` de forma asíncrona, potencialmente sobre cualquier hilo que no tenga la señal bloqueada. |

`src/main.cpp:568-573` lanza el hilo HTTP y `src/main.cpp:576-611` mantiene el
bucle de señales en el hilo principal. Por tanto, a partir de
`src/main.cpp:457` (arranque del sampler) y `src/main.cpp:568` (arranque del
HTTP) conviven, como mínimo, tres contextos que acceden a estado compartido.

### 2.2 Inventario de estado compartido

| Estado | Definición | Escritor | Lectores | Protección actual |
|---|---|---|---|---|
| `cfg` | `src/main.cpp:355` | Hilo principal en `src/main.cpp:603` (`cfg = recargada`) | `/config` en `src/main.cpp:525-527` y `src/http/handler_config.cpp:23-33` | Ninguna |
| `Storage::db_` | `src/storage/storage.hpp:102` | Hilo sampler en `src/sampler/sampler.cpp:60` | Hilos HTTP en `src/main.cpp:486`, `src/main.cpp:538`, `src/http/handler_history.cpp:95`, `src/http/handler_prometheus.cpp:15` | Ninguna |
| `Storage::maxEntries_` | `src/storage/storage.hpp:103` | `setMaxEntries()` en `src/storage/storage.cpp:56` | `save()` en `src/storage/storage.cpp:187` | Ninguna |
| `GestorAlertas::db_` | `src/alertas/gestor_alertas.hpp:94` | `evaluar()` en `src/alertas/gestor_alertas.cpp:57-66` | `obtenerHistorial()` en `src/alertas/gestor_alertas.cpp:84-113` | Ninguna |
| `GestorAlertas::alertas_` | `src/alertas/gestor_alertas.hpp:95` | `addAlerta()` y `setActiva()` | `getAlertas()` en `src/http/handler_alerts.cpp:56` | Ninguna; solo el orden de arranque |
| `g_shutdown_requested` | `src/utils/signal_handler.cpp:8` | `handler()` en `src/utils/signal_handler.cpp:12` | `is_shutdown_requested()` en `src/utils/signal_handler.cpp:21-23` | `std::atomic<bool>` lock-free |
| `g_reload_requested` | `src/utils/signal_handler.cpp:9` | `reloadHandler()` en `src/utils/signal_handler.cpp:18` | `consume_reload_request()` en `src/main.cpp:582` | `std::atomic<bool>` lock-free |
| `isRunning` | `src/utils/signal_handler.cpp:7` | `handler()` en `src/utils/signal_handler.cpp:13` | `src/main.cpp:576` | `std::atomic<bool>` lock-free |
| `Sampler::corriendo_` | `src/sampler/sampler.hpp:46` | `iniciar()`/`detener()` | `/ready` en `src/main.cpp:487` | `std::atomic<bool>` |
| `Logger::nivelMinimo_` | `src/utils/logging/logger.hpp:47` | `setMinLevel()` | `imprimir()` | `std::mutex` |

La tabla muestra que las banderas de señales y el estado del sampler sí usan
`std::atomic`, mientras que la configuración y las dos conexiones SQLite no
tienen sincronización alguna.

### 2.3 Contrato de `SQLiteCpp` 3.3.1

El proyecto usa `SQLiteCpp` 3.3.1 (`cmake/Dependencies.cmake:24-29`). Esa
versión documenta explícitamente que un objeto `SQLite::Database` **no debe
compartirse entre hilos** y que el modo *serialized* de SQLite no está soportado
por la envoltura, porque comparte sentencias precompiladas mediante un puntero
interno. Por tanto, la comprobación relevante no es solo si SQLite fue
compilado con `SQLITE_THREADSAFE=1`, sino que el propio contrato de la clase
prohíbe el uso concurrente de una misma conexión.

Esto convierte los hallazgos H-02 y H-03 en incumplimientos directos del
contrato de la dependencia, no solo en riesgos teóricos.

## 3. Hallazgos

### H-01 · Carrera de datos sobre `cfg` entre `SIGHUP` y `GET /config` · **Alto**

**Evidencia**

- La ruta `/config` captura `cfg` por referencia:
  `src/main.cpp:525-527`.

  ```cpp
  server.Get("/config", [&cfg](const httplib::Request&, httplib::Response& res) {
      res.set_content(chuspapulse::http::handleConfig(cfg), "application/json");
  });
  ```

- `handleConfig()` lee `config.sampler.intervalo_segundos`,
  `config.servidor.puerto`, `config.nivel_log` y `config.output_format`:
  `src/http/handler_config.cpp:23-33`.
- `Config` contiene miembros `std::string` (`servidor.host`, `storage.ruta_db`,
  `nivel_log`, `output_format`): `src/config/config.hpp:63-72`.
- Al recibir `SIGHUP`, el hilo principal crea una copia local
  (`Config recargada = cfg;`), valida y luego reasigna el objeto completo:
  `src/main.cpp:582-603`. La asignación `cfg = recargada;` está en
  `src/main.cpp:603`.
- El propio código reconoce que `cfg` puede reemplazarse, pero solo copia
  `host` y `puerto` antes de lanzar el hilo HTTP:
  `src/main.cpp:564-567`. La lambda de `/config` no recibe esa misma
  protección.

**Riesgo**

Un hilo HTTP puede estar leyendo los `std::string` de `cfg` dentro de
`handleConfig()` mientras el hilo principal ejecuta la asignación de copia de
`Config`. Leer y escribir el mismo objeto `std::string` sin sincronización es
comportamiento indefinido: la asignación puede liberar o reubicar el búfer
mientras el lector lo recorre, produciendo desde una respuesta con datos
truncados hasta un *use-after-free* y la caída del proceso.

Además, la recarga solo actualiza `cfg`; el sampler, el servidor, el logger,
la base de datos y los umbrales siguen usando los valores del arranque. Después
de un `SIGHUP`, `/config` puede mostrar un `interval_ms`, `http_port` o
`log_level` nuevos que en realidad no están aplicados, lo que induce a error a
quien opera el agente.

**Recomendación**

1. Publicar la configuración como un objeto inmutable. Una opción compatible con
   C++17 es `std::shared_ptr<const Config>` protegido por un `std::mutex`:
   el hilo principal construye un `Config` nuevo y lo intercambia bajo el mutex;
   los handlers copian el `shared_ptr` bajo el mismo mutex y leen una instantánea
   inmutable.
2. No capturar `cfg` por referencia en ninguna ruta después de arrancar los
   hilos. Pasar un `std::function<Config()>` o un publicador de configuración.
3. Definir explícitamente qué campos se aplican en caliente y cuáles requieren
   reinicio; no publicar en `/config` valores que no estén en vigor.
4. Añadir una prueba de estrés con `ThreadSanitizer` que ejecute `GET /config`
   mientras se envían varios `SIGHUP`.

**Verificación**

La carrera se puede reproducir con el comando de la sección 5.5. `TSan` debe
señalar el acceso concurrente entre `handleConfig()` y la asignación de
`src/main.cpp:603`.

---

### H-02 · `Storage` comparte una única conexión `SQLiteCpp` entre sampler y HTTP · **Crítico**

**Evidencia**

- `Storage` guarda una sola conexión y un límite de retención:
  `src/storage/storage.hpp:101-104`.

  ```cpp
  SQLite::Database db_;
  std::size_t maxEntries_ = 3600;
  ```

- El hilo sampler llama a `storage_.save(snapshot)` en
  `src/sampler/sampler.cpp:58-67`; `save()` usa `db_` en
  `src/storage/storage.cpp:157-188`.
- Los hilos HTTP usan la misma instancia y la misma conexión:
  - `/ready` llama a `storage.total()`: `src/main.cpp:481-492`.
  - `/alerts` llama a `storage.last()`: `src/main.cpp:530-542`.
  - `/metrics` y `/metrics/prometheus` llaman a `renderizarUltimoSnapshotPrometheus(storage)`,
    que ejecuta `storage.last()`: `src/http/handler_metrics.cpp:33` y
    `src/http/handler_prometheus.cpp:12-23`.
  - `/metrics/history` llama a `storage.history(...)`:
    `src/http/handler_history.cpp:94-104`.
- `Storage` no declara mutex ni otro mecanismo de exclusión:
  `src/storage/storage.hpp:21-104`. Ninguno de sus métodos toma un lock:
  `src/storage/storage.cpp:45-324`.
- `cpp-httplib` atiende las peticiones en un pool de hilos, por lo que no solo
  compiten el sampler y un handler: también pueden competir dos o más handlers
  entre sí.
- El contrato de `SQLiteCpp` 3.3.1 prohíbe compartir un objeto
  `SQLite::Database` entre hilos (ver sección 2.3).
- `maxEntries_` es un `std::size_t` sin protección. `save()` lo lee en
  `src/storage/storage.cpp:187` y `setMaxEntries()` lo escribe en
  `src/storage/storage.cpp:56`. Aunque `main()` no llama a `setMaxEntries()`,
  es un método público y los tests ya lo usan.
- La conexión de `Storage` se abre sin *busy timeout*:
  `src/storage/storage.cpp:45-46`. En cambio, la conexión de alertas se abre con
  `5000` ms: `src/main.cpp:421-424`. El valor por defecto de `SQLiteCpp` es
  `0` ms.

**Riesgo**

El uso concurrente de la misma conexión `SQLiteCpp` es comportamiento
indefinido según el contrato de la dependencia. En la práctica puede provocar
corrupción de estado interno, errores de sentencia, bloqueos, respuestas
inconsistentes o caída del proceso.

Con *busy timeout* `0`, cualquier contención con la conexión de alertas o con
otra escritura se traduce inmediatamente en `SQLITE_BUSY`. El hilo del sampler
captura la excepción y solo escribe en `std::cerr`
(`src/sampler/sampler.cpp:58-67`), por lo que el snapshot se pierde y el
historial queda incompleto sin que el operador reciba una señal clara.

**Recomendación**

1. Añadir un `mutable std::mutex` a `Storage` y tomar el lock en **todos** los
   métodos públicos (`save`, `last`, `history`, `total`, `exportToCSV`,
   `getPromedio`, `setMaxEntries`). Es la mitigación mínima y compatible con el
   contrato de `SQLiteCpp`.
2. Alternativa de mayor rendimiento: una conexión por hilo (o `thread_local`),
   manteniendo WAL y un *busy timeout* común; o un hilo dedicado a la base de
   datos con una cola de operaciones.
3. Configurar `db_.setBusyTimeout(5000)` o pasar el parámetro
   `aBusyTimeoutMs` al constructor de `SQLite::Database`.
4. Proteger `maxEntries_` con el mismo mutex o declararlo `std::atomic`.
5. Ejecutar `INSERT` y poda dentro de una transacción (`BEGIN IMMEDIATE` …
   `COMMIT`) para que un fallo no deje estados intermedios.
6. Añadir una prueba de estrés con peticiones concurrentes a `/metrics`,
   `/metrics/history`, `/alerts`, `/alerts/history` y `/ready` mientras el
   sampler guarda.

**Verificación**

La sección 5.6 reproduce la contención. `TSan` puede no instrumentar la
biblioteca `libsqlite3` del sistema, pero el uso concurrente del objeto
`SQLite::Database` y las carreras sobre `maxEntries_` sí son observables en el
código de usuario; complementar con `Helgrind` y con la prueba de estrés.

---

### H-03 · `GestorAlertas` sin sincronización y conexión de alertas compartida · **Alto**

**Evidencia**

- El estado del gestor es privado pero no está protegido:
  `src/alertas/gestor_alertas.hpp:93-96`.

  ```cpp
  SQLite::Database* db_{nullptr};
  std::vector<AlertaUmbral> alertas_;
  std::function<void(const std::string&)> callback_;
  ```

- `evaluar()` se ejecuta en el hilo sampler a través del callback de
  `src/main.cpp:449-456`. Dentro de `evaluar()` cambia el estado de cada alerta
  (`alerta.setActiva(cumple)`) y escribe en la tabla `alerts` usando `db_`:
  `src/alertas/gestor_alertas.cpp:23-74`.
- `/alerts` itera `gestor.getAlertas()` y evalúa cada alerta:
  `src/http/handler_alerts.cpp:49-70`.
- `/alerts/history` llama a `gestor.obtenerHistorial(...)`, que usa la misma
  conexión `db_`: `src/http/handler_alerts_history.cpp:101-105` y
  `src/alertas/gestor_alertas.cpp:84-113`.
- `db_` apunta a `alertasDb`, una única conexión creada en
  `src/main.cpp:421-426`. Por tanto, el hilo sampler (`evaluar()` → `INSERT`) y
  los hilos HTTP (`obtenerHistorial()` → `SELECT`) comparten la misma conexión
  `SQLiteCpp`, con el mismo problema de contrato que en H-02.
- `obtenerHistorial()` captura y silencia cualquier excepción:
  `src/alertas/gestor_alertas.cpp:109-111`. Una contención o un error de SQLite
  se traduce en un historial vacío o parcial sin diagnóstico.
- `getAlertas()` devuelve una referencia constante al vector interno:
  `src/alertas/gestor_alertas.hpp:80-82`. `addAlerta()` hace `push_back` sobre
  ese vector: `src/alertas/gestor_alertas.cpp:15-17`.

**Evaluación matizada**

En el flujo actual, `addAlerta()` y `setCallback()` se ejecutan antes de
`sampler.iniciar()` (`src/main.cpp:426-457`), por lo que el vector no cambia de
tamaño mientras los handlers lo recorren. Además, `handleAlerts()` no lee
`AlertaUmbral::activa()`; recalcula la condición con `alerta.evaluar(snap)`.
Eso evita hoy una carrera sobre el `bool activa_` de
`src/alertas/alerta_umbral.hpp:70`.

Sin embargo, la seguridad es accidental: no hay ninguna barrera que impida
llamar a `addAlerta()` o `setCallback()` después de arrancar el sampler, ni que
impida que un futuro handler lea `activa()`. La clase no documenta ese contrato
de inicialización. El recurso que sí se comparte concurrentemente en el flujo
actual es la conexión `db_`.

**Riesgo**

- Uso concurrente de una conexión `SQLiteCpp` entre sampler y HTTP: mismo
  riesgo de H-02, con pérdida silenciosa de alertas o de historial. El *busy
  timeout* de `5000` ms de `alertasDb` evita el fallo inmediato, pero puede
  retener un hilo HTTP hasta cinco segundos.
- Si se registra una alerta en caliente, `push_back` puede reasignar el vector
  mientras `/alerts` lo recorre: iteradores invalidados, *use-after-free*.
- Si `/alerts` empieza a consultar `activa()` para reflejar el estado real,
  aparece una carrera sobre `activa_`.
- `getAlertas()` permite que el llamador conserve una referencia al estado
  interno más allá de la vida útil del gestor.

**Recomendación**

1. Añadir un `mutable std::mutex` a `GestorAlertas` y proteger `evaluar()`,
   `addAlerta()`, `setCallback()`, `cantidadAlertas()`, `getAlertas()` y
   `obtenerHistorial()`.
2. Devolver una copia del vector (`std::vector<AlertaUmbral> getAlertas() const`)
   o una instantánea de solo lectura; no exponer referencias al estado interno.
3. Declarar `AlertaUmbral::activa_` como `std::atomic<bool>` o mantenerlo
   siempre bajo el mutex del gestor.
4. No compartir `alertasDb` entre hilos: usar una conexión por hilo o serializar
   el acceso con el mutex del gestor. Configurar un *busy timeout* explícito.
5. Propagar o registrar los errores de `obtenerHistorial()` en lugar de
   silenciarlos.
6. Documentar que `addAlerta()`/`setCallback()` son de inicialización, o
   hacerlos seguros para uso en caliente.
7. Añadir una prueba con `TSan` que ejecute `/alerts` y `/alerts/history`
   mientras el sampler evalúa alertas.

---

### H-04 · Instalación y portabilidad del manejador de señales · **Medio**

**Evidencia**

- Las banderas son atómicas y el handler solo hace `store`:
  `src/utils/signal_handler.cpp:4-19`.

  ```cpp
  static_assert(std::atomic<bool>::is_always_lock_free,
                "Signal flags require lock-free atomic<bool>.");

  void handler(int) {
    g_shutdown_requested.store(true, std::memory_order_relaxed);
    isRunning.store(false, std::memory_order_relaxed);
  }
  ```

- La recarga se difiere correctamente al bucle principal; el handler solo marca
  la solicitud: `src/utils/signal_handler.cpp:16-19` y
  `src/main.cpp:582-608`.
- Las señales se registran con `std::signal()`:
  `src/utils/signal_handler.cpp:30-36`.
- `setupSignalHandler()` se llama en `src/main.cpp:461`, después de construir
  `Storage` y `GestorAlertas` (`src/main.cpp:416-437`) y después de arrancar el
  sampler (`src/main.cpp:457`).
- El hilo HTTP se lanza en `src/main.cpp:568`, ya con el manejador instalado.
- `isRunning` se declara mediante un `extern` manual en `src/main.cpp:204-206`;
  no existe `signal_handler.hpp`.
- `g_shutdown_requested` y `is_shutdown_requested()` no se usan fuera de
  `src/utils/signal_handler.cpp`. `isRunning` es la única bandera que consulta
  el bucle principal.
- No se comprueba el valor de retorno de `std::signal()` (`SIG_ERR`).

**Evaluación de async-signal-safety**

El handler actual **no** llama a `malloc`, `new`, `printf`, `std::string`,
mutex, condition variables ni a ninguna función no reentrante. Solo ejecuta
`std::atomic<bool>::store` con orden `relaxed`. En C++17, las operaciones
atómicas sin bloqueo son señal-seguras, y el `static_assert` de
`src/utils/signal_handler.cpp:4-5` garantiza que `std::atomic<bool>` sea siempre
lock-free en la plataforma de compilación. Por tanto, el cuerpo del handler es
correcto desde el punto de vista de async-signal-safety.

El uso de `std::memory_order_relaxed` también es adecuado: las banderas no
publican otros datos a través de la operación atómica. `isRunning` solo comunica
la intención de terminar, `g_reload_requested` solo comunica que hay que releer
el archivo y `consume_reload_request()` usa `exchange` para reclamar la
solicitud una sola vez. No se necesita una relación *happens-before* adicional
porque la configuración se lee del sistema de archivos en el hilo principal, no
se transfiere mediante la bandera.

La debilidad está en el registro y en el ciclo de vida:

- `std::signal()` tiene semántica dependiente de la implementación. En algunas
  plataformas puede restablecer el manejador por defecto o no ofrecer control
  sobre `SA_RESTART`; `sigaction()` es la opción explícita en POSIX.
- Si llega `SIGINT` o `SIGTERM` antes de `src/main.cpp:461`, se aplica la acción
  por defecto y el proceso termina sin ejecutar el apagado limpio de
  `src/main.cpp:613-620`.
- No se bloquean las señales en los hilos de trabajo. Aunque el handler es
  seguro, la entrega puede ocurrir en cualquier hilo; una estrategia con
  `pthread_sigmask()` + `sigwait()` o un *self-pipe* daría un punto de entrega
  determinista.
- `SIGHUP` solo se registra si está definido
  (`src/utils/signal_handler.cpp:33-35`); en Windows no hay recarga por señal.
- Varios `SIGHUP` entre dos sondeos se coalescen en una sola recarga. Es
  aceptable, pero debe documentarse.
- La declaración `extern std::atomic<bool> isRunning;` repetida en
  `src/main.cpp:204` duplica el contrato en lugar de usar una cabecera común.

**Recomendación**

1. Crear `src/utils/signal_handler.hpp` con las declaraciones de `isRunning`,
   `setupSignalHandler()` y `consume_reload_request()`, e incluirla desde
   `src/main.cpp`; eliminar el `extern` manual.
2. Instalar los manejadores al principio de `main()`, antes de construir
   objetos con hilos o abrir la base de datos.
3. En POSIX, usar `sigaction()` con `SA_RESTART`, bloquear las señales tratadas
   en los hilos de trabajo con `pthread_sigmask()` y atenderlas en un hilo
   dedicado con `sigwait()`, o usar un `eventfd`/`self-pipe`. Si se mantiene
   `std::signal()`, documentar la dependencia de la semántica POSIX.
4. Consolidar el apagado en una sola bandera atómica; eliminar
   `g_shutdown_requested` e `is_shutdown_requested()` o usarlas de forma
   coherente.
5. Comprobar `std::signal(...) == SIG_ERR` y registrar el fallo.
6. Mantener el handler limitado a operaciones atómicas lock-free y conservar el
   `static_assert` como defensa de compilación.
7. Añadir pruebas que envíen `SIGINT`, `SIGTERM` y `SIGHUP` durante el arranque
   y durante la ejecución.

---

### H-05 · Ciclo de vida del `Sampler`, excepciones no estándar y desbordamiento del intervalo · **Medio**

**Evidencia**

- `corriendo_` es `std::atomic<bool>` (`src/sampler/sampler.hpp:46`) y
  `corriendo()` lo lee de forma atómica (`src/sampler/sampler.cpp:105-107`).
  `/ready` usa esa lectura (`src/main.cpp:487`). Esta parte es correcta.
- `iniciar()` hace comprobación y asignación no atómicas:
  `src/sampler/sampler.cpp:26-31`. `detener()` hace lo mismo:
  `src/sampler/sampler.cpp:91-96`. Dos llamadas concurrentes podrían arrancar
  dos hilos o intentar un `join()` desde dos hilos; el `std::thread` no está
  protegido.
- El hilo captura `this` (`src/sampler/sampler.cpp:34`) y el destructor llama a
  `detener()` (`src/sampler/sampler.cpp:22-24`), lo que garantiza el `join` si
  el objeto se destruye correctamente.
- Si el constructor de `std::thread` lanza `std::system_error`, `corriendo_` ya
  quedó en `true` (`src/sampler/sampler.cpp:31-34`) y el objeto no puede
  reintentar `iniciar()` porque la comprobación inicial lo considera activo.
- Si `detener()` se ejecuta mientras el sampler está dentro de
  `storage_.save()` o del callback, el ciclo actual termina antes de salir
  (`src/sampler/sampler.cpp:31-87`). El apagado espera ese ciclo
  (`src/sampler/sampler.cpp:100-102`), por lo que puede tardar lo que tarde el
  colector o la base de datos.
- Los `catch` cubren solo `std::exception`:
  `src/sampler/sampler.cpp:50-55`, `src/sampler/sampler.cpp:62-66` y
  `src/sampler/sampler.cpp:72-76`. Una excepción no estándar (por ejemplo,
  `throw 42`) escapa del hilo y provoca `std::terminate`.
- `intervaloMs_` es un `int` sin validación dentro del `Sampler`
  (`src/sampler/sampler.hpp:43`). `resolver_intervalo_ms()` multiplica
  `config.sampler.intervalo_segundos` (un `std::int64_t`) por `1000` y devuelve
  `int` (`src/cli/arg_parser.cpp:238-247`). La configuración solo rechaza
  `intervalo_segundos <= 0` (`src/config/config.cpp:263-270`), sin cota
  superior. Un valor enorme puede desbordar la multiplicación o truncarse a un
  `int` negativo; `cv_.wait_for()` con duración negativa
  (`src/sampler/sampler.cpp:79-86`) devolvería de inmediato y el sampler
  entraría en un bucle de CPU.
- `snapshot.metricas.insert(...)` no reserva capacidad
  (`src/sampler/sampler.cpp:45-48`), lo que provoca reasignaciones en cada
  ciclo.
- Los errores se escriben directamente en `std::cerr`
  (`src/sampler/sampler.cpp:52-54`, `62-66`, `73-75`), fuera del `Logger` y de
  su mutex.

**Riesgo**

- Arranque/parada concurrentes: doble hilo, `join` inválido o bloqueo.
- Excepciones no estándar: terminación abrupta del proceso sin apagado limpio.
- Intervalo negativo o desbordado: busy loop, CPU al 100 %, presión sobre la
  base de datos.
- Reasignaciones y copias innecesarias en el camino caliente.

**Recomendación**

1. Proteger el ciclo de vida con un mutex y una máquina de estados
   (`Detenido`, `Arrancando`, `Corriendo`, `Deteniendo`) o con un `compare_exchange`
   sobre `corriendo_` para impedir dobles arranques.
2. Validar el intervalo en `Sampler` y en `resolver_intervalo_ms()`:
   `1 <= intervaloMs <= INTERVALO_MAX_MS` (por ejemplo, `3600000`), y comprobar
   el desbordamiento antes de multiplicar.
3. Añadir `catch (...)` en el hilo sampler y en el callback para no terminar el
   proceso por una excepción no estándar.
4. Usar `Logger::instancia()` en lugar de `std::cerr` directo.
5. Reservar la capacidad de `snapshot.metricas` a partir de la suma de métricas
   de los colectores.
6. Documentar que `iniciar()`/`detener()` se llaman desde el hilo principal;
   si se quiere soportar uso concurrente, implementarlo explícitamente.

---

### H-06 · Consistencia de `Storage`: poda no transaccional, `last()` ambiguo y promedio truncado · **Medio**

**Evidencia**

- `pruneSnapshots()` ejecuta un `SELECT COUNT(*)` y después un `DELETE`
  separados: `src/storage/storage.cpp:15-40`.
- `save()` hace el `INSERT` y luego llama a `pruneSnapshots()` sin transacción:
  `src/storage/storage.cpp:157-188`.
- `last()` ordena solo por `timestamp`:
  `src/storage/storage.cpp:219-224`.

  ```sql
  SELECT ... FROM snapshots ORDER BY timestamp DESC LIMIT 1;
  ```

- `snapshot.timestamp` se asigna con `std::time(nullptr)`, con resolución de
  segundos: `src/sampler/sampler.cpp:37-38`. Con intervalos menores a un
  segundo (el CLI admite desde `101` ms, `src/cli/arg_parser.h:11`) varios
  snapshots comparten timestamp y `last()` devuelve uno arbitrario.
- `history()` recibe `limit` y lo enlaza como `int64_t`, sin acotarlo dentro de
  `Storage`: `src/storage/storage.cpp:233-264`.
- `getPromedio()` llama a `history(desde, ahora)` con el límite por defecto de
  `1000`: `src/storage/storage.hpp:64-67` y
  `src/storage/storage.cpp:272-278`. Si la ventana contiene más de 1000
  snapshots, el promedio se calcula solo sobre los primeros 1000.
- `rowToSnapshot()` construye 10 métricas sin reservar:
  `src/storage/storage.cpp:191-217`.

**Riesgo**

- La poda no transaccional puede sobre-borrar si en el futuro hay más de un
  escritor, o dejar filas de más si el proceso falla entre el `INSERT` y el
  `DELETE`.
- `last()` puede devolver un snapshot anterior dentro del mismo segundo, lo que
  afecta a `/metrics`, `/metrics/prometheus` y `/alerts`.
- El promedio puede ser incorrecto en ventanas largas o con muestreo rápido.
- Un límite grande solicitado por la API pública puede reservar mucha memoria.

**Recomendación**

1. Envolver `INSERT` + poda en una transacción `BEGIN IMMEDIATE`/`COMMIT`, o
   hacer la poda con una única sentencia `DELETE` basada en `rowid` y el límite.
2. Ordenar `last()` por `timestamp DESC, rowid DESC` para desempatar de forma
   determinista.
3. Acotar el `limit` dentro de `Storage::history()` (por ejemplo, máximo
   10000) y documentarlo.
4. Implementar `getPromedio()` con una consulta de agregación
   (`AVG(cpu_usage)`, etc.) o eliminar el límite por defecto y consultar la
   ventana completa con un tope explícito.
5. Reservar los vectores de métricas y snapshots cuando se conozca el tamaño.

---

### H-07 · `exportToCSV()` usa una ruta temporal predecible y tiene una ventana TOCTOU · **Bajo**

**Evidencia**

- El temporal se construye concatenando `.tmp` a la ruta de destino:
  `src/storage/storage.cpp:60-67`.
- Se abre con `std::ofstream` (sin `O_EXCL`), se escribe y se cierra:
  `src/storage/storage.cpp:66-120`.
- El movimiento final usa `std::filesystem::rename()`:
  `src/storage/storage.cpp:129-154`.
- En Windows, si el destino existe se comprueba con `is_regular_file()`, se
  elimina y se reintenta el `rename()`:
  `src/storage/storage.cpp:132-145`. Entre la comprobación y el borrado hay una
  ventana TOCTOU.
- No se hace `fsync` del archivo ni del directorio antes del `rename()`.
- `exportToCSV()` no se invoca desde `main()`; es API pública y está cubierta
  por tests.

**Riesgo**

- Si el proceso se ejecuta con privilegios en un directorio escribible por
  terceros, un enlace simbólico en `<ruta>.tmp` puede hacer que se escriba o
  trunque un archivo arbitrario.
- Dos exportaciones concurrentes a la misma ruta comparten el mismo temporal y
  pueden corromperse o fallar en el `rename()`.
- Un corte de energía después del `rename()` puede dejar datos no durables.

**Recomendación**

1. Crear el temporal con `mkstemp()`/`O_CREAT|O_EXCL` en el mismo directorio
   que el destino, con un nombre aleatorio.
2. Escribir, hacer `flush` + `fsync` y luego `rename()`; hacer `fsync` del
   directorio si se requiere durabilidad.
3. Eliminar el temporal en todas las rutas de error.
4. Serializar exportaciones a la misma ruta con un mutex o documentar que la
   función no es segura para uso concurrente.
5. Evitar el patrón comprobar-y-borrar de Windows; usar una estrategia atómica
   o un nombre de destino único.

---

### H-08 · Presión de memoria y límites de respuesta · **Medio**

**Evidencia**

- `/metrics/history` acepta `limite` hasta `10000`
  (`src/http/handler_history.cpp:86-99`). `Storage::history()` materializa
  todos los snapshots y `FormatterJSON::formatearHistorial()` construye el JSON
  completo en memoria antes de enviarlo:
  `src/storage/storage.cpp:258-263` y
  `src/formatters/formatter_json.cpp:38-67`.
- `/alerts/history` acepta hasta `1000` registros
  (`src/http/handler_alerts_history.cpp:87-99`) y los serializa completos.
- `/ready` ejecuta `storage.total()` en cada sondeo
  (`src/main.cpp:481-492`), lo que implica un `SELECT COUNT(*)` sobre
  `snapshots` (`src/storage/storage.cpp:266-270`).
- `run_once_mode()` guarda todas las métricas en `all_metrics` y luego las copia
  una por una al snapshot: `src/main.cpp:226-242`.
- `construirMetricSnapshot()` vuelve a leer `/proc/meminfo` mediante
  `getRamUsage()` en cada evaluación de alertas
  (`src/main.cpp:294-328`). Esa función se invoca tanto desde el hilo sampler
  (`src/main.cpp:453-455`) como desde `/alerts` en un hilo HTTP
  (`src/main.cpp:536-542`).
- `serializarProcesosTop()` está acotado a 100 procesos
  (`src/main.cpp:38-40` y `src/main.cpp:83-98`), por lo que ese endpoint no
  presenta el mismo riesgo.

**Riesgo**

Aunque no se observan fugas de memoria, varias peticiones concurrentes pueden
multiplicar las copias de snapshots y los cuerpos JSON, elevar el uso de heap y
competir por la conexión SQLite. `/ready` es especialmente sensible porque los
orquestadores suelen sondearlo con frecuencia y cada sondeo ejecuta un
`COUNT(*)` completo.

**Recomendación**

1. Mover las métricas de `all_metrics` al snapshot (`std::move` o
   `insert` con iteradores de movimiento) en lugar de copiarlas.
2. Reservar `snapshot.metricas` antes de insertar.
3. Cachear el conteo de snapshots para `/ready` o usar una consulta ligera
   (`SELECT MAX(rowid)`), actualizada por el sampler.
4. Paginar o transmitir el historial en lugar de construir todo el JSON en
   memoria; reducir los máximos de `limite` si no son necesarios.
5. Reutilizar la métrica de memoria ya recolectada en el snapshot en lugar de
   releer `/proc/meminfo` en cada evaluación.

---

## 4. Evaluación de memoria y RAII

### 4.1 Aspectos correctos

- `Storage` es dueño de su `SQLite::Database` por valor
  (`src/storage/storage.hpp:102`); las sentencias `SQLite::Statement` son
  objetos RAII locales en cada método.
- `Sampler` es dueño de `std::thread` y llama a `join()` en `detener()`
  (`src/sampler/sampler.cpp:100-102`); el destructor también detiene el hilo
  (`src/sampler/sampler.cpp:22-24`).
- `run_once_mode()` usa `std::unique_ptr<IFormatter>` para el formateador
  (`src/main.cpp:245`), sin `new`/`delete` manuales.
- `Logger` protege su nivel mínimo y su salida con `std::mutex`
  (`src/utils/logging/logger.cpp:42-48` y `src/utils/logging/logger.cpp:57-60`).
- El apagado de `main()` detiene el servidor, espera al hilo HTTP y luego
  detiene el sampler antes de destruir los objetos locales
  (`src/main.cpp:613-620`). El orden de destrucción es coherente con las
  referencias capturadas por los handlers.
- Las consultas SQL usan parámetros enlazados (`query.bind(...)`) en
  `src/storage/storage.cpp:173-184` y `src/alertas/gestor_alertas.cpp:61-66`,
  lo que evita inyección SQL en esos puntos.

### 4.2 Riesgos de vida útil

- `GestorAlertas::db_` es un puntero no propietario
  (`src/alertas/gestor_alertas.hpp:94`). El objeto debe vivir menos que la
  conexión que referencia. En `main()` el orden de declaración
  (`alertasDb` antes de `gestorAlertas`, `src/main.cpp:421-426`) hace que la
  destrucción sea segura, pero el contrato no está documentado.
- Los handlers capturan por referencia `cfg`, `storage`, `gestorAlertas`,
  `sampler`, `start_time` y `formatterJson`
  (`src/main.cpp:470-561`). La seguridad depende de que `server.stop()` y
  `http_thread.join()` terminen antes de destruir esos objetos
  (`src/main.cpp:615-617`). Si una excepción no capturada termina el proceso
  antes, no hay apagado limpio.
- `Sampler` captura `this` en el hilo (`src/sampler/sampler.cpp:34`) y el
  callback captura `&gestorAlertas` (`src/main.cpp:453-455`). El destructor del
  sampler se ejecuta antes que el del gestor, y `detener()` hace `join()`, por lo
  que la referencia sigue viva durante el último ciclo. Es correcto, pero
  conviene documentarlo.

### 4.3 Observaciones menores

- Los handlers y el sampler escriben directamente en `std::cerr`
  (`src/sampler/sampler.cpp:52-54`, `src/http/handler_alerts.cpp:90-97`,
  `src/http/handler_health.cpp:130`, `src/http/handler_health.cpp:166`). No hay
  carrera de datos sobre el stream, pero las líneas pueden intercalarse con las
  del `Logger`. Enrutar todo por `Logger` facilita la correlación.
- `/alerts` reconstruye el estado desde `storage.last()` y vuelve a evaluar las
  condiciones (`src/main.cpp:530-542` y `src/http/handler_alerts.cpp:49-70`) en
  lugar de leer el estado que el sampler ya evaluó. Esto evita hoy la carrera
  sobre `activa_`, pero puede devolver un resultado distinto si el snapshot
  almacenado está atrasado. Si se cambia a leer `GestorAlertas`, hacerlo bajo el
  mutex propuesto en H-03.
- `SIGHUP` se atiende en el bucle principal con un sondeo cada `100` ms
  (`src/main.cpp:610`). La recarga puede tardar hasta ese intervalo; es
  aceptable, pero debe formar parte del contrato operativo.

## 5. Comandos de comprobación

Los comandos siguientes se ejecutan desde la raíz del repositorio. No requieren
modificar archivos del proyecto.

### 5.1 Compilación y tests base

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### 5.2 AddressSanitizer y UBSan para los tests

La opción del repositorio `BUILD_WITH_ASAN` añade
`-fsanitize=address,undefined` a los objetivos de `tests/`
(`tests/CMakeLists.txt:14-20`):

```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTS=ON -DBUILD_WITH_ASAN=ON
cmake --build build-asan --parallel

ASAN_OPTIONS=detect_leaks=1:abort_on_error=1:strict_string_checks=1 \
UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
ctest --test-dir build-asan --output-on-failure
```

### 5.3 AddressSanitizer y UBSan para el binario del agente

`BUILD_WITH_ASAN` no propaga los flags al target `chuspapulse`, que se crea en
`src/CMakeLists.txt`. Para instrumentar también el binario principal:

```bash
cmake -S . -B build-asan-main -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=OFF \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan-main --parallel

ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 \
UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
./build-asan-main/bin/chuspapulse --config /tmp/pulso-tsan.toml
```

Para el modo daemon, usar la configuración temporal de la sección 5.5 y enviar
peticiones con `curl` mientras el proceso está en ejecución.

### 5.4 ThreadSanitizer

`ThreadSanitizer` y `AddressSanitizer` no deben combinarse en la misma
compilación. Crear un build separado:

```bash
cmake -S . -B build-tsan -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON \
  -DCMAKE_CXX_FLAGS="-fsanitize=thread -fno-omit-frame-pointer -g -O1" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=thread"
cmake --build build-tsan --parallel

TSAN_OPTIONS="halt_on_error=1:second_deadlock_stack=1:history_size=7" \
ctest --test-dir build-tsan --output-on-failure
```

Para instrumentar solo el agente:

```bash
cmake -S . -B build-tsan-main -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=OFF \
  -DCMAKE_CXX_FLAGS="-fsanitize=thread -fno-omit-frame-pointer -g -O1" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=thread"
cmake --build build-tsan-main --parallel
```

### 5.5 Reproducir la carrera de `cfg` con `SIGHUP`

Crear una configuración temporal con puerto y base de datos aislados:

```bash
cat > /tmp/pulso-tsan.toml <<'EOF'
[general]
nivel_log = "info"

[http]
host = "127.0.0.1"
puerto = 18080

[sampler]
intervalo_segundos = 1

[storage]
ruta_db = "/tmp/pulso-tsan.db"

[alertas]
cpu_max = 80.0
ram_max = 85.0
disco_max = 90.0
EOF

rm -f /tmp/pulso-tsan.db /tmp/pulso-tsan.db-wal /tmp/pulso-tsan.db-shm
```

Ejecutar el agente instrumentado y alternar `GET /config` con `SIGHUP`:

```bash
TSAN_OPTIONS="halt_on_error=0:second_deadlock_stack=1" \
./build-tsan/bin/chuspapulse --config /tmp/pulso-tsan.toml \
  2>/tmp/pulso-tsan-cfg.log &
PID=$!
sleep 1

for i in $(seq 1 100); do
  curl -fsS http://127.0.0.1:18080/config >/dev/null &
  kill -HUP "$PID"
done

sleep 2
kill -TERM "$PID"
wait "$PID" || true
grep -n "WARNING: ThreadSanitizer" /tmp/pulso-tsan-cfg.log || true
```

`TSan` debe reportar la escritura de `src/main.cpp:603` y la lectura de
`src/http/handler_config.cpp:23-33`.

### 5.6 Reproducir la contención de `Storage` y `GestorAlertas`

Con el mismo binario instrumentado, lanzar peticiones concurrentes a los
endpoints que leen la base de datos mientras el sampler escribe:

```bash
TSAN_OPTIONS="halt_on_error=0:second_deadlock_stack=1" \
./build-tsan/bin/chuspapulse --config /tmp/pulso-tsan.toml --interval 101 \
  2>/tmp/pulso-tsan-db.log &
PID=$!
sleep 1

for i in $(seq 1 100); do
  curl -fsS http://127.0.0.1:18080/metrics >/dev/null &
  curl -fsS 'http://127.0.0.1:18080/metrics/history?limite=100' >/dev/null &
  curl -fsS http://127.0.0.1:18080/alerts >/dev/null &
  curl -fsS 'http://127.0.0.1:18080/alerts/history?limite=100' >/dev/null &
  curl -fsS http://127.0.0.1:18080/ready >/dev/null &
done

sleep 2
kill -TERM "$PID"
wait "$PID" || true
grep -n "WARNING: ThreadSanitizer" /tmp/pulso-tsan-db.log || true
```

`TSan` puede no instrumentar la `libsqlite3` del sistema. Aun así, el uso
concurrente del objeto `SQLite::Database` y las carreras sobre `maxEntries_`
están en código de usuario. Complementar con `Helgrind`:

```bash
valgrind --tool=helgrind --error-exitcode=1 \
  --log-file=/tmp/helgrind-chuspapulse.log \
  ./build/bin/chuspapulse --config /tmp/pulso-tsan.toml
```

### 5.7 Análisis estático

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTS=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build --parallel

cppcheck --enable=warning,performance,portability --std=c++17 src/

clang-tidy -p build --config-file=.clang-tidy \
  src/main.cpp \
  src/sampler/sampler.cpp \
  src/storage/storage.cpp \
  src/utils/signal_handler.cpp
```

### 5.8 Resultados esperados

- Antes de las mitigaciones: `TSan` debe reportar H-01 (carrera sobre `cfg`) y
  puede reportar H-02/H-03 si el uso del objeto de conexión se observa en código
  instrumentado. `ASan` puede detectar el *use-after-free* de H-01 si el estrés
  coincide con la reasignación de un `std::string`, aunque las carreras no son
  su especialidad.
- Después de las mitigaciones: sin advertencias de `TSan` en el código propio,
  `ASan`/`UBSan` sin errores, `ctest` en verde y `cppcheck`/`clang-tidy` sin
  hallazgos nuevos.
- Las advertencias de terceros (`httplib`, `nlohmann`, `SQLiteCpp`) deben
  revisarse antes de añadir supresiones; no se deben silenciar sin justificar.

## 6. Plan de mitigación priorizado

| Prioridad | Hallazgo | Cambio propuesto | Verificación |
|---|---|---|---|
| 1 | H-02 | Mutex en `Storage` y *busy timeout*; no compartir `SQLite::Database` entre hilos. | `TSan` + estrés 5.6 |
| 2 | H-03 | Mutex en `GestorAlertas`; conexión de alertas por hilo o serializada; devolver copias. | `TSan` + estrés 5.6 |
| 3 | H-01 | Publicar `Config` inmutable o proteger `cfg` con mutex; `/config` lee una instantánea. | `TSan` + estrés 5.5 |
| 4 | H-04 | Cabecera de señales, `sigaction`/`sigwait`, instalación temprana y bandera única. | Pruebas de señales + `ASan` |
| 5 | H-05 | Máquina de estados del sampler, `catch (...)`, validación del intervalo. | Tests + `TSan` |
| 6 | H-06 | Transacción de poda, desempate por `rowid`, límites y promedio completo. | Tests de `Storage` |
| 7 | H-08 | Reservas, movimiento, caché de conteo y paginación. | `ASan` + prueba de carga |
| 8 | H-07 | Temporal único con `O_EXCL`, `fsync` y limpieza. | Tests de `exportToCSV` |

## 7. Criterios de aceptación de esta revisión

- [x] El documento cita rutas y símbolos concretos de `src/main.cpp`,
  `src/sampler/sampler.cpp`, `src/storage/storage.cpp` y
  `src/utils/signal_handler.cpp`.
- [x] Evalúa explícitamente la concurrencia de `SIGHUP` y `cfg` (H-01, H-04).
- [x] Evalúa la thread-safety de `Storage` (H-02, H-06, H-07).
- [x] Evalúa la thread-safety de `GestorAlertas` (H-03).
- [x] Evalúa el uso de `std::atomic` y las funciones async-signal-safe (H-04 y
  sección 4.1).
- [x] Propone mitigaciones verificables y comandos con `ASan`, `UBSan` y `TSan`
  (secciones 5.2 a 5.6).
- [x] No se modifica ningún archivo fuera de
  `security/revisiones/memoria-y-cpp17.md`.

## 8. Conclusión

El manejador de señales está bien acotado: solo usa operaciones atómicas
lock-free y delega la recarga al hilo principal, por lo que no se detectan
funciones no async-signal-safe dentro del handler. Las banderas
`std::atomic<bool>` del sampler y de las señales son correctas.

Los riesgos principales no están en el handler, sino en el estado compartido sin
sincronización: `cfg` entre `SIGHUP` y `/config`, la conexión `SQLite::Database`
de `Storage` entre el sampler y los handlers HTTP, y la conexión y el estado de
`GestorAlertas`. Los dos últimos incumplen directamente el contrato de
thread-safety de `SQLiteCpp` 3.3.1. La corrección debe priorizar la exclusión
mutua o el aislamiento de las conexiones, y confirmarse con `TSan` y pruebas de
estrés concurrentes.
