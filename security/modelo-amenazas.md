# Modelo de amenazas de ChuspaPulse

> **Estado:** vigente para la rama `dev` en el commit `35b82c0`.
>
> **Alcance:** agente C++17 `chuspapulse`, servidor HTTP, configuración TOML y
> variables de entorno, almacenamiento SQLite, colectores de `/proc` y
> despliegue en contenedor, systemd y Kubernetes.
>
> **Naturaleza del documento:** análisis estático y propuesta de controles. No
> modifica el código ni los manifiestos; las referencias a archivos y líneas
> describen el estado auditado.

## 1. Resumen ejecutivo

ChuspaPulse es un agente de observabilidad que lee métricas del sistema y las
expone por HTTP. Su superficie principal no es la ejecución de comandos, sino la
**confidencialidad y disponibilidad de la telemetría**, junto con la integridad
de la configuración y de la base SQLite.

Riesgos principales, en orden de prioridad:

1. **HTTP sin autenticación ni TLS.** El servidor se registra con
   `server.listen()` sobre HTTP plano (`src/main.cpp:568-573`) y no hay
   middleware de autenticación. Además, el valor por defecto de
   `servidor.host` es `0.0.0.0` (`src/config/config.hpp:50-53`,
   `pulso.toml`). Cualquier cliente con acceso de red puede leer métricas,
   historial, configuración, alertas y la lista de procesos. Si el puerto se
   publica, también puede agotar recursos.
2. **`/config` como reconocimiento.** Hoy solo expone cinco campos
   (`src/http/handler_config.cpp:23-33`), ninguno secreto, pero revela versión,
   puerto, nivel de log, formato y cadencia. Es una ayuda directa para
   fingerprinting y para elegir un ataque. Si en el futuro se añaden campos,
   el endpoint puede convertirse en una fuga.
3. **`/metrics/history` resiste inyección SQL, pero no agotamiento de
   recursos.** La validación entera y el uso de parámetros enlazados
   (`src/http/handler_history.cpp:45-104`,
   `src/storage/storage.cpp:233-263`) eliminan la inyección SQL clásica. El
   riesgo residual es de disponibilidad: `limite` admite hasta `10000`
   registros, se serializa todo el JSON en memoria y no hay límite de tasa.
4. **La configuración y la base de datos dependen de permisos del sistema de
   archivos.** El agente no verifica que `pulso.toml`, el directorio de trabajo
   o `chuspapulse.db` no sean escribibles por terceros. Un usuario local con
   escritura sobre la configuración puede cambiar el host, el puerto, la ruta
   de la base o los umbrales; con escritura sobre la base puede alterar el
   historial.
5. **El despliegue por defecto es razonablemente no privilegiado, pero el
   operador puede anularlo.** La imagen usa `USER chuspapulse`
   (`Dockerfile:49`), systemd aplica un perfil de endurecimiento
   (`deploy/systemd/chuspapulse.service:23-45`) y el DaemonSet declara
   `runAsNonRoot`, `drop: ALL`, `readOnlyRootFilesystem` y seccomp
   (`deploy/k8s/daemonset.yaml:48-68`). Sin embargo, ejecutar el binario como
   `root`, usar `--privileged`, montar el socket de Docker o habilitar
   `hostPID` cambia por completo el impacto de cualquier fallo.
6. **La cadena de suministro no está fijada de forma inmutable.** Las
   dependencias se descargan con `FetchContent` usando etiquetas Git
   (`cmake/Dependencies.cmake:4-31`) y la imagen se referencia por etiqueta
   mutable en Kubernetes (`deploy/k8s/daemonset.yaml:60`).

**Decisión operativa:** mientras no existan TLS y autenticación propias, el
agente debe escuchar en `127.0.0.1` o quedar detrás de un proxy reverso con
TLS, autenticación y limitación de tasa, y nunca publicarse directamente en
Internet.

## 2. Alcance, método y supuestos

### 2.1 Dentro del alcance

- Binario y línea de comandos (`src/main.cpp`, `src/cli/`).
- Carga de configuración TOML y variables `CHUSPAPULSE_*`
  (`src/config/config.cpp`).
- Servidor HTTP de `cpp-httplib` v0.15.3 y sus handlers
  (`src/main.cpp:469-561`, `src/http/`).
- Almacenamiento SQLite y su esquema (`src/storage/`).
- Colectores de CPU, memoria, disco, red, procesos y temperatura
  (`src/collectors/`, `src/platform/linux/`).
- Empaquetado y despliegue en Docker, systemd, Ansible, Compose, Helm y
  Kubernetes (`Dockerfile`, `deploy/`).
- Dependencias de terceros en cuanto a versión y procedencia
  (`cmake/Dependencies.cmake`).

### 2.2 Fuera del alcance

- Vulnerabilidades del kernel Linux, del runtime de contenedores o del
  hipervisor.
- Seguridad física del host.
- Seguridad de Prometheus, Grafana o del proxy reverso, salvo su papel como
  control compensatorio.
- Ingeniería social y compromiso de las credenciales del repositorio.
- Análisis dinámico de explotación; este documento es estático y propone
  verificaciones reproducibles.

### 2.3 Supuestos

1. El repositorio y la imagen se construyen desde una fuente confiable.
2. El host aplica autenticación local; los usuarios sin privilegios no pueden
   escribir en `/etc`, `/usr/local/bin` ni en el directorio de datos.
3. El agente no necesita privilegios especiales para leer `/proc`, `/sys` ni
   `/proc/net/dev`; la documentación lo confirma en `docs/seguridad.md:38-51`.
4. El puerto HTTP puede estar expuesto a una red de gestión, no
   necesariamente a Internet.
5. Los umbrales y métricas no contienen secretos de aplicación; los datos
   sensibles son de infraestructura (nombres de procesos, carga, memoria,
   disco y red).

### 2.4 Escalas de probabilidad, impacto y prioridad

| Nivel | Probabilidad | Impacto | Prioridad |
|---|---|---|---|
| **Bajo** | Requiere acceso local, configuración errónea difícil o cadena de varios fallos. | Divulgación menor, degradación acotada o dato no crítico. | **P2:** backlog, se corrige en el ciclo normal. |
| **Medio** | Ocurre con un atacante con acceso a la red de gestión o un usuario local con permisos limitados. | Exposición de telemetría, pérdida parcial de historial o interrupción breve. | **P1:** siguiente iteración; control compensatorio obligatorio. |
| **Alto** | Ocurre en un despliegue por defecto alcanzable por red o con un archivo mal protegido. | Divulgación amplia, alteración de datos, caída del agente o pérdida de monitoreo. | **P0:** antes de exponer el servicio o de aceptar el despliegue. |
| **Crítico** | Se combina con exposición pública o ejecución como `root`. | Compromiso del host, pérdida total de integridad o indisponibilidad prolongada. | **P0:** bloquea la puesta en producción. |

El nivel de riesgo de la sección 6 se asigna cualitativamente combinando
probabilidad e impacto; no es una multiplicación aritmética. Un impacto
`Crítico` con probabilidad `Baja` sigue siendo `Alto` y exige control.

## 3. Arquitectura, activos y fronteras de confianza

### 3.1 Vista de componentes y flujos

```text
                         +-----------------------------+
   Operador / CI  ---->  |  CLI + TOML + env           |
   (usuario local)       |  src/main.cpp, src/config/  |
                         +--------------+--------------+
                                        |
                                        v
                         +-----------------------------+
                         |  Proceso chuspapulse        |
                         |  hilo principal             |
                         |  hilo sampler               |
                         |  pool HTTP (cpp-httplib)     |
                         +--+----------+-----------+---+
                            |          |           |
              +-------------+          |           +------------------+
              |                        |                              |
              v                        v                              v
   +---------------------+   +----------------------+   +----------------------+
   | Colectores /proc    |   | SQLite               |   | HTTP 0.0.0.0:8080    |
   | CPU, RAM, disco,    |   | chuspapulse.db       |   | /metrics, /history,  |
   | red, procesos       |   | snapshots + alerts   |   | /config, /alerts...  |
   +----------+----------+   +----------+-----------+   +----------+-----------+
              |                         |                          |
              v                         v                          v
      kernel /proc, /sys        disco / volumen             red de gestión
                                                              |
                                              +---------------+---------------+
                                              |                               |
                                              v                               v
                                      Prometheus / Grafana              curl / atacante
```

El binario se construye con dependencias descargadas por red y se despliega
como proceso systemd o contenedor. Esa cadena build -> imagen -> runtime es
una frontera de confianza adicional.

### 3.2 Inventario de activos

| ID | Activo | Ubicación | Propietario | C | I | D | Criticidad |
|---|---|---|---|---|---|---|---|
| A-01 | Snapshots de métricas | Tabla `snapshots` en `chuspapulse.db` | Operador del host | Media | Alta | Media | Alta |
| A-02 | Historial de alertas | Tabla `alerts` en `chuspapulse.db` | Operador del host | Media | Alta | Media | Alta |
| A-03 | Configuración efectiva | TOML, entorno, `cfg` en memoria | Operador / orquestador | Alta | Alta | Alta | Alta |
| A-04 | Archivo y directorio SQLite | `storage.ruta_db`, WAL y `-shm` | Operador del host | Alta | Alta | Alta | Alta |
| A-05 | Telemetría del sistema | `/proc/stat`, `/proc/meminfo`, `/proc/net/dev`, `/proc/[pid]/*` | Kernel / host | Alta | Media | Media | Alta |
| A-06 | Disponibilidad del agente | Proceso, hilos, puerto 8080 | Operador | Baja | Media | Alta | Alta |
| A-07 | Logs del agente | stderr, journald o stdout del contenedor | Operador | Media | Media | Media | Media |
| A-08 | Binario, imagen y dependencias | `/usr/local/bin/chuspapulse`, imagen Docker | Equipo de desarrollo | Baja | Alta | Alta | Alta |
| A-09 | Manifiestos de despliegue | `Dockerfile`, `deploy/` | Equipo de desarrollo / operador | Baja | Alta | Alta | Alta |
| A-10 | Credenciales y claves TLS futuras | aún no implementadas | Operador | Alta | Alta | Alta | Alta (previsto) |

`C`, `I` y `D` significan confidencialidad, integridad y disponibilidad. La
telemetría no contiene secretos de aplicación, pero sí revela hábitos,
capacidad, nombres de procesos y momentos de incidentes.

### 3.3 Fronteras de confianza

| ID | Frontera | Cruce | Control actual | Riesgo si falla |
|---|---|---|---|---|
| TB-01 | Red de gestión <-> HTTP | Cliente no autenticado hacia `0.0.0.0:8080` | Solo validación de parámetros; no hay auth, TLS ni rate limit | Lectura de telemetría y DoS |
| TB-02 | Usuario local <-> CLI | Ejecución del binario y argumentos | Permisos del sistema operativo; sin setuid | Configuración o rutas arbitrarias si el usuario es el mismo |
| TB-03 | Sistema de archivos <-> configuración | Lectura de TOML y escritura de logs/DB | Permisos del archivo; Ansible usa `0640` root:grupo | Alteración de host, puerto, ruta DB o umbrales |
| TB-04 | Entorno / orquestador <-> agente | Variables `CHUSPAPULSE_*` | Precedencia documentada; validación parcial | Sobrescritura de configuración; posible fuga de secretos futuros |
| TB-05 | Agente <-> kernel | Lectura de `/proc` y `/sys` | Permisos de lectura estándar; sin capacidades | Divulgación de procesos y recursos del host |
| TB-06 | Agente <-> SQLite | Apertura y escritura de `chuspapulse.db` | `OPEN_READWRITE\|OPEN_CREATE`, WAL, permisos del volumen | Corrupción, borrado o lectura de datos |
| TB-07 | Contenedor <-> nodo | Namespaces, volúmenes, red, capabilities | `USER` no root, `drop: ALL`, seccomp, `readOnlyRootFilesystem` en K8s | Escape o acceso al host si se relajan controles |
| TB-08 | Build <-> dependencias | `FetchContent` y `apt-get` durante la construcción | Etiquetas Git y paquetes de Ubuntu | Imagen o binario manipulado |
| TB-09 | Consumidor de métricas <-> agente | Prometheus, Grafana o cualquier cliente HTTP | Segmentación de red, si existe | SSRF, recolección no autorizada o intoxicación de dashboards |

### 3.4 Perfiles de atacante

| Perfil | Capacidad | Objetivo típico |
|---|---|---|
| Atacante de red no autenticado | Alcanza el puerto 8080; no tiene credenciales | Leer configuración, procesos e historial; agotar recursos |
| Usuario local sin privilegios | Escribe en directorios de usuario o en un archivo mal protegido | Manipular configuración, base o umbrales; ocultar actividad |
| Contenedor vecino o pod comprometido | Alcanza el servicio por la red del clúster | Descubrir el nodo, recolectar telemetría o saturar el agente |
| Operador descuidado | Ejecuta como root, publica el puerto o monta rutas del host | Amplificar cualquier fallo hasta compromiso total |
| Atacante de cadena de suministro | Controla una etiqueta Git, un paquete o una imagen | Ejecutar código en el build o en el runtime |
| Cliente de monitoreo malicioso | Consulta endpoints repetidamente o con parámetros costosos | DoS, intoxicación de series o reconocimiento |

## 4. Análisis STRIDE por componente

STRIDE se aplica a cada componente con las seis categorías: **S** spoofing,
**T** tampering, **R** repudiation, **I** information disclosure, **D** denial
of service y **E** elevation of privilege. La columna "Brecha" indica lo que
falta o lo que depende del despliegue.

### 4.1 CLI

La CLI se analiza en `src/cli/arg_parser.h` y `src/main.cpp:334-364`. El parser
valida `--interval` entre `101` y `3600000` ms
(`src/cli/arg_parser.h:9-12`), `--metrics` contra una lista cerrada y
`--config` como ruta de archivo. No hay ejecución de shell ni `system()`.

| Categoría | Amenaza | Evidencia | Control actual | Brecha |
|---|---|---|---|---|
| **S** Spoofing | Un usuario local ejecuta el binario con la identidad del servicio o con un `--config` distinto para simular otra instancia. | `src/cli/arg_parser.h:35-49`; `src/main.cpp:340-344` | Identidad del sistema operativo; el binario no es setuid | Un usuario con permiso de ejecución puede iniciar otra instancia y competir por el puerto o la base |
| **T** Tampering | Manipulación de argumentos o del TOML apuntado por `--config`. | `src/main.cpp:340-357` | Validación de tipos y rangos en el parser | No se verifica la propiedad ni el hash del archivo; `--config` acepta cualquier ruta legible |
| **R** Repudiation | No queda registro de quién inició el agente, con qué argumentos ni con qué archivo. | El log inicial solo registra versión, puerto y ruta de la base (`src/main.cpp:378`, `412-413`) | Logs del servicio | No se registra `argv`, UID ni hash del archivo de configuración |
| **I** Information disclosure | Un error de carga imprime la ruta y el mensaje del parser; un valor de entorno inválido se refleja en el error. | `src/main.cpp:355-364`; `src/config/config.cpp:45-67` | Mensaje local por stderr | Puede revelar rutas internas o valores de configuración en logs compartidos |
| **D** Denial of service | Argumentos enormes o rutas especiales agotan memoria o bloquean el arranque. | Parser y `std::filesystem` | Límites del sistema operativo; `INTERVALO_MAX_MS` | No hay límite explícito para la longitud de `--config`; el impacto es local |
| **E** Elevation of privilege | Ejecutar el binario como `root` o mediante `sudo` para obtener más lectura de `/proc`. | `Dockerfile:49`; `deploy/systemd/chuspapulse.service:9-10` | Usuario dedicado en los despliegues incluidos | Nada impide que un operador lo ejecute como root; el impacto sería total |

**Controles recomendados:** binario propiedad de `root` y modo `0755`,
directorio de configuración `0755`, archivo `0640` root:grupo, ejecución
exclusiva con el usuario del servicio, y registro del UID, `argv` y hash del
TOML al arrancar. No se debe aceptar `--config` desde una ruta escribible por
usuarios no confiables.

### 4.2 Configuración TOML y variables de entorno

La configuración se carga desde TOML y luego se sobrescribe con
`CHUSPAPULSE_SERVIDOR_HOST`, `CHUSPAPULSE_SERVIDOR_PUERTO`,
`CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS`, `CHUSPAPULSE_STORAGE_RUTA_DB`,
`CHUSPAPULSE_NIVEL_LOG` y `CHUSPAPULSE_OUTPUT_FORMAT`
(`src/config/config.cpp:71-97`). La precedencia es entorno > TOML > valores por
defecto (`docs/configuracion_agente.md:9`).

| Categoría | Amenaza | Evidencia | Control actual | Brecha |
|---|---|---|---|---|
| **S** Spoofing | Un archivo o entorno controlado por un tercero se presenta como configuración legítima. | `src/config/config.cpp:71-97`; `src/main.cpp:340-344` | El operador elige la ruta; Ansible instala el TOML como `0640` root:grupo | No hay firma, hash ni verificación de propietario antes de cargar |
| **T** Tampering | Alterar `host`, `puerto`, `ruta_db`, `nivel_log` o umbrales en un archivo escribible. | `src/config/config.cpp:74-96`; `pulso.toml` | Validación de puerto, intervalo, nivel y formato | `host` y `ruta_db` no se restringen a valores seguros; un archivo world-writable permite cambiar la ruta de la base |
| **R** Repudiation | Cambios de configuración sin atribución; `SIGHUP` registra campos, pero no al autor. | `src/main.cpp:582-603` | Log de `camposModificados` | No hay auditoría de identidad ni de integridad del archivo |
| **I** Information disclosure | Futuras claves API/TLS en TOML o entorno; hoy no existen, pero el diseño no separa secretos. | `docs/seguridad.md:16-25` (funciones previstas) | Ninguna, porque aún no hay secretos | Si se añaden secretos al TOML o a `CHUSPAPULSE_*`, quedarán en el proceso, la imagen o los logs |
| **D** Denial of service | Un TOML existente pero mal formado impide el arranque; una recarga inválida conserva la configuración anterior. | `src/main.cpp:350-364`; `src/config/config.cpp:200-230`, `334-349` | Si el archivo existe y es inválido, el arranque falla; si no existe, se usan valores por defecto (`docs/configuracion_agente.md:15`) | Un atacante con escritura puede provocar un fallo de arranque o una recarga denegada; un archivo ausente arranca con `0.0.0.0` por defecto |
| **E** Elevation of privilege | Cambiar `ruta_db` para que el servicio abra o cree un archivo en una ubicación sensible, o cambiar `host` para exponerlo. | `src/config/config.cpp:74-88`; `src/storage/storage.cpp:45-52` | El proceso corre sin privilegios en los despliegues incluidos | Si el servicio corre como root o con un volumen amplio, la ruta arbitraria amplía el impacto |

**Controles recomendados:** archivo `0640` root:grupo y directorio
`/etc/chuspapulse` `0755`; validar que `ruta_db` sea una ruta absoluta dentro de
un directorio permitido; rechazar archivos o directorios escribibles por
terceros; no aceptar secretos por variables de entorno visibles en
`/proc/<pid>/environ`; registrar el hash del TOML aplicado; mantener el
principio de fallo cerrado.

### 4.3 Servidor HTTP sin autenticación

El servidor registra `GET /health`, `/ready`, `/version`, `/config`, `/alerts`,
`/metrics`, `/metrics/history`, `/metrics/prometheus`, `/alerts/history` y
`/processes/top` (`src/main.cpp:469-561`). `cpp-httplib` v0.15.3 se configura
con `server.listen()` (`src/main.cpp:568-573`), no con `ssl::Server`, y no hay
middleware de autenticación ni de limitación de tasa. La documentación lo
reconoce explícitamente (`docs/seguridad.md:60-113`).

| Categoría | Amenaza | Evidencia | Control actual | Brecha |
|---|---|---|---|---|
| **S** Spoofing | Cualquier cliente puede actuar como consumidor legítimo; no hay identidad de cliente. | `src/main.cpp:469-561`; `docs/seguridad.md:60-70` | Ninguno | No hay API key, mTLS ni autenticación básica |
| **T** Tampering | Un intermediario modifica respuestas o solicitudes al no haber TLS; además, `SIGHUP` puede cambiar `cfg` mientras `/config` lo lee. | `src/main.cpp:525-527`, `568-573`, `603` | Validación de parámetros; JSON bien escapado | Sin TLS no hay integridad en tránsito; la carrera de `cfg` puede devolver una instantánea incoherente |
| **R** Repudiation | No se registra la IP, el endpoint, el código de respuesta ni el momento de cada petición. | No hay `set_logger` ni log de acceso en `src/main.cpp` | Logs de aplicación, no de acceso | Un abuso o una recolección no autorizada no es atribuible |
| **I** Information disclosure | Lectura de configuración, historial, alertas, métricas y nombres de procesos sin credenciales. | `/config` (`src/main.cpp:525-527`), `/processes/top` (`:560-561`), `/metrics/history` (`:553`) | Solo se ocultan campos no incluidos en `/config` | La telemetría y los nombres de procesos quedan expuestos a toda la red alcanzable |
| **D** Denial of service | Peticiones repetidas a `/metrics/history`, `/processes/top`, `/ready` o `/alerts` consumen CPU, memoria, SQLite y heap; no hay rate limit. | `src/http/handler_history.cpp:86-104`; `src/main.cpp:112-151`, `481-492` | Límites de `limite` y `limit`; respuestas de error | Los topes son altos y no hay cuota por cliente ni backpressure; los timeouts de socket de `httplib` son el único límite |
| **E** Elevation of privilege | Si se añade autenticación solo en un proxy, el puerto directo sigue siendo accesible y permite saltarse el control; un fallo en un handler o dependencia se ejecuta con los privilegios del agente. | `src/main.cpp:568-573`; despliegues con `ports: "8080:8080"` | Aislamiento de red, si el operador lo configura | No hay defensa en profundidad: la autenticación no está en el agente |

**Controles recomendados:** escuchar en `127.0.0.1` por defecto; publicar solo
a través de un proxy reverso con TLS 1.2+, autenticación y rate limiting;
aplicar firewall o `NetworkPolicy` de denegación por defecto; limitar los
métodos a `GET`; reducir los topes de historial; añadir timeouts y límites de
cuerpo en el proxy; registrar accesos con IP, ruta, estado y latencia sin
incluir query strings sensibles; deshabilitar `/config` y `/processes/top`
cuando no sean necesarios.

### 4.4 Almacenamiento SQLite

`Storage` mantiene una única conexión `SQLite::Database`
(`src/storage/storage.hpp:102`), abre el archivo con
`OPEN_READWRITE | OPEN_CREATE`, activa WAL e inicializa el esquema
(`src/storage/storage.cpp:45-52`). El gestor de alertas abre una segunda
conexión a la misma base con timeout de 5000 ms (`src/main.cpp:421-426`). El
esquema crea `snapshots` y `alerts` (`src/storage/schema.cpp:5-45`).

| Categoría | Amenaza | Evidencia | Control actual | Brecha |
|---|---|---|---|---|
| **S** Spoofing | Un proceso local con permiso de escritura se hace pasar por el agente y modifica filas o el esquema. | `src/storage/storage.cpp:45-52`; permisos del volumen | WAL y esquema idempotente | SQLite no tiene autenticación propia; la identidad depende del sistema de archivos |
| **T** Tampering | Alteración directa de `snapshots` o `alerts`, o sustitución del archivo SQLite. | `src/storage/storage.cpp:157-188`; `src/storage/schema.cpp` | Permisos del archivo y del volumen; `UMask=0077` en systemd | No se verifica integridad de filas ni se firma el histórico; el atacante local con escritura puede cambiar datos |
| **R** Repudiation | No hay auditoría de escrituras ni de accesos a la base; el agente no registra quién insertó o leyó. | `src/storage/storage.cpp`; `src/alertas/gestor_alertas.cpp` | Logs de errores | Las modificaciones directas con `sqlite3` no dejan rastro en el agente |
| **I** Information disclosure | Lectura del histórico de carga, memoria, disco, red y alertas; el archivo no está cifrado en reposo. | `src/storage/storage.cpp:233-264`; `docs/api.md:72-140` | Permisos del archivo y del volumen | Un backup, un volumen compartido o un usuario local pueden leer todo el histórico |
| **D** Denial of service | Contención de escritura, bloqueo, disco lleno o corrupción; `Storage` no configura busy timeout y comparte una conexión entre sampler y HTTP. | `src/storage/storage.cpp:45-46`, `157-188`; `src/sampler/sampler.cpp:60`; `src/http/handler_history.cpp:95` | WAL; timeout de 5000 ms solo en `alertasDb` | La conexión principal usa el timeout por defecto (`0` ms); no hay mutex ni reintentos; un `SQLITE_BUSY` puede perder un snapshot |
| **E** Elevation of privilege | `ruta_db` configurable permite abrir o crear un archivo en una ruta distinta; una extensión SQLite cargada por un atacante podría ejecutar código si se habilita. | `src/config/config.cpp:86-88`; `src/storage/storage.cpp:45-46` | SQLite no carga extensiones por defecto; el proceso no es root | Si el agente corre con privilegios, una ruta arbitraria puede escribir fuera del volumen previsto |

**Controles recomendados:** archivo `0600` y directorio `0700` propiedad del
usuario del servicio; volumen dedicado y backups con los mismos permisos;
`PRAGMA integrity_check` periódico; timeout explícito en la conexión principal;
serializar el acceso a la conexión o usar una conexión por hilo; no habilitar
extensiones; validar `ruta_db`; monitorizar espacio libre y errores
`SQLITE_BUSY`/`SQLITE_CORRUPT`.

### 4.5 Colectores y `/proc`

Los colectores leen `/proc/stat`, `/proc/meminfo`, `/proc/net/dev`,
`/proc/[pid]/stat` y `/proc/[pid]/status`
(`src/platform/linux/collector_cpu.cpp`, `collector_memory.cpp`,
`collector_network.cpp`, `src/collectors/procesos/top_procesos.cpp:199-330`).
`/processes/top` recorre todos los PIDs y devuelve nombre, CPU y RSS
(`src/main.cpp:76-98`, `src/main.cpp:112-151`).

| Categoría | Amenaza | Evidencia | Control actual | Brecha |
|---|---|---|---|---|
| **S** Spoofing | Un contenedor o montaje puede presentar un `/proc` falso si el atacante controla el namespace o el montaje. | Lecturas directas de rutas fijas | Namespaces del contenedor; el agente no usa `hostPID` por defecto | Si se habilita `hostPID` o se monta un `/proc` manipulable, la telemetría deja de ser confiable |
| **T** Tampering | El nombre de un proceso es controlable por quien lo crea (`prctl(PR_SET_NAME)`); puede contener caracteres de control o nombres engañosos. | `src/collectors/procesos/top_procesos.cpp:238-250`; serialización en `src/main.cpp:83-97` | JSON escapa caracteres; se devuelve el campo `comm` | No se normaliza ni se limita la longitud; un nombre malicioso puede confundir dashboards o análisis humanos |
| **R** Repudiation | Las métricas no tienen procedencia ni firma; no se puede demostrar que un snapshot provino del kernel en un momento dado. | `src/sampler/sampler.cpp:37-48`; `src/storage/storage.cpp:157-188` | Timestamp local y almacenamiento append-only lógico | No hay hash encadenado ni fuente verificable |
| **I** Information disclosure | `/proc` revela nombres de procesos, consumo y actividad; `/processes/top` los publica sin autenticación. | `src/main.cpp:560-561`, `76-98` | Solo se leen campos necesarios | En un host real, los nombres de procesos pueden revelar software, clientes o incidentes |
| **D** Denial of service | Cada petición a `/processes/top` recorre `/proc` y puede muestrear dos veces; no hay caché ni rate limit. | `src/main.cpp:112-151`; `src/collectors/procesos/top_procesos.cpp:387-488` | Límite de 100 procesos en la respuesta | El coste de enumerar todos los PIDs no depende del límite de salida |
| **E** Elevation of privilege | Los colectores se ejecutan con los privilegios del agente; si es root, puede leer más `/proc` y más procesos. | `docs/seguridad.md:38-51` | Usuario dedicado en los despliegues incluidos | La lectura de `/proc` no requiere capabilities, pero ejecutar como root amplía el impacto de cualquier fallo |

**Controles recomendados:** ejecutar sin `hostPID` salvo necesidad explícita;
si se mide el nodo, documentar el cambio de frontera y restringir el acceso a
`/processes/top`; mantener el agente sin capabilities; limitar y sanear los
nombres de procesos; cachear o precalcular la lista de procesos; aplicar rate
limit; no registrar nombres crudos en logs.

### 4.6 Docker y despliegue

La imagen final usa `ubuntu:22.04`, instala solo `libsqlite3-0`, crea el usuario
`chuspapulse`, establece `WORKDIR /data` y ejecuta como ese usuario
(`Dockerfile:32-51`). El DaemonSet aplica un `securityContext` restrictivo
(`deploy/k8s/daemonset.yaml:48-68`), systemd aplica un perfil amplio de
endurecimiento (`deploy/systemd/chuspapulse.service:23-45`) y Ansible instala
la configuración como `0640` root:grupo
(`deploy/ansible/playbook-chuspapulse.yml:60-67`). El `docker-compose.yml`
publica `8080:8080` y no añade las mismas restricciones que Kubernetes
(`deploy/docker-compose.yml:20-48`).

| Categoría | Amenaza | Evidencia | Control actual | Brecha |
|---|---|---|---|---|
| **S** Spoofing | Una etiqueta de imagen mutable o una dependencia Git sustituida se presenta como el artefacto legítimo. | `deploy/k8s/daemonset.yaml:60`; `cmake/Dependencies.cmake:4-31` | Etiquetas versionadas; `imagePullPolicy: IfNotPresent` | No se usa digest `@sha256` ni commit SHA; una etiqueta puede reescribirse |
| **T** Tampering | Modificación de la imagen, de los paquetes `apt` o de los manifiestos antes del despliegue. | `Dockerfile:9-41`; `deploy/` | Revisión en Git y build local | No hay firma de imagen, SBOM ni verificación de procedencia |
| **R** Repudiation | No queda registro de qué imagen, configuración o variables se desplegaron en cada nodo. | `deploy/k8s/daemonset.yaml`; `deploy/helm/values.yaml` | Historial de Git y del orquestador | No se registra el digest efectivo ni el hash de configuración en el arranque |
| **I** Information disclosure | Futuras variables con secretos en el Pod o en `docker inspect`; hoy no hay secretos en la imagen. | `Dockerfile`; `src/config/config.cpp:71-97` | Imagen sin secretos; configuración por volumen o entorno | El entorno es legible por el mismo UID y por quien pueda inspeccionar el contenedor |
| **D** Denial of service | Límites de recursos solo en Kubernetes; Compose no los define; el volumen `emptyDir` pierde datos al reiniciar el Pod. | `deploy/k8s/daemonset.yaml:73-79`, `101-104`; `deploy/docker-compose.yml` | Límites en K8s y reinicio automático | Compose sin límites; `emptyDir` no persiste el histórico; un disco lleno detiene las escrituras |
| **E** Elevation of privilege | Ejecutar con `--privileged`, `--user 0`, `hostPath`, socket de Docker o `hostPID` convierte un fallo del agente en acceso al nodo. | `Dockerfile:49`; `deploy/k8s/daemonset.yaml:48-68` | No root, `drop: ALL`, seccomp, `readOnlyRootFilesystem` en K8s | El operador puede anularlo; Compose no declara `read_only`, `cap_drop`, `security_opt` ni usuario explícito |

**Controles recomendados:** fijar imágenes por digest y dependencias por commit
SHA; firmar y escanear imágenes; generar SBOM; mantener `runAsNonRoot`,
`allowPrivilegeEscalation: false`, `readOnlyRootFilesystem`, `drop: ALL` y
seccomp; no montar el socket de Docker ni rutas del host; aplicar
`NetworkPolicy`; definir límites de CPU/memoria también en Compose; usar un
volumen persistente para el histórico y backups; registrar el digest y el hash
de configuración al arrancar.

## 5. Análisis detallado de los riesgos exigidos

### 5.1 Exposición de `/config`

**Estado actual.** `GET /config` captura `cfg` por referencia y llama a
`handleConfig()` (`src/main.cpp:525-527`). La respuesta contiene exactamente:

| Campo | Origen | Sensibilidad |
|---|---|---|
| `interval_ms` | `sampler.intervalo_segundos * 1000` | Baja: cadencia de recolección |
| `http_port` | `servidor.puerto` | Baja: ayuda a fingerprinting |
| `log_level` | `nivel_log` | Baja: puede indicar modo debug |
| `output_format` | `output_format` | Baja: formato de salida |
| `version` | `APP_VERSION` | Media: permite buscar vulnerabilidades conocidas de esa versión |

Evidencia: `src/http/handler_config.cpp:23-33`; ejemplo documentado en
`docs/api.md:223-245`. **No se exponen** `servidor.host`, `storage.ruta_db`,
`umbrales`, variables de entorno ni claves.

**Riesgos.**

- **Reconocimiento:** un atacante confirma que el servicio es ChuspaPulse, su
  versión, el puerto y la cadencia. Con eso prioriza exploits o decide si vale
  la pena saturarlo.
- **Divulgación futura:** si se añade un campo sensible (por ejemplo, una API
  key, una ruta interna o un umbral), el endpoint lo publicará salvo que se
  mantenga una lista blanca estricta.
- **Inconsistencia tras `SIGHUP`:** el bucle principal reasigna `cfg` en
  `src/main.cpp:603`, pero el servidor, el sampler, el logger, la base y los
  umbrales siguen con los valores de arranque (comentario en
  `src/main.cpp:577-581`). `/config` puede mostrar un valor que no está
  aplicado, lo que induce a error al operador.
- **Carrera de datos:** la asignación de `cfg` y la lectura en `/config`
  comparten `std::string` sin sincronización; además de la inconsistencia,
  puede producir comportamiento indefinido. Es un riesgo de integridad y
  disponibilidad, no solo de información.

**Controles.**

1. Mantener una lista blanca explícita de campos públicos y una prueba que
   falle si aparece un campo nuevo no revisado.
2. No incluir nunca secretos, rutas absolutas, host de escucha ni umbrales.
3. Publicar una instantánea inmutable de la configuración aplicada, no una
   referencia mutable; si un campo no se aplica en caliente, no mostrarlo como
   activo.
4. Permitir deshabilitar `/config` por configuración o bloquearlo en el proxy
   cuando no se use.
5. Restringir el endpoint a la red de gestión.

**Verificación.**

```bash
# Debe devolver solo las cinco claves conocidas.
curl -fsS http://127.0.0.1:8080/config | jq 'keys'

# No debe contener rutas, host ni umbrales.
curl -fsS http://127.0.0.1:8080/config \
  | jq 'has("ruta_db") or has("host") or has("umbrales")'   # false

# Comparar antes y después de un SIGHUP: no debe mostrar como activo
# un valor que el agente no haya aplicado.
```

### 5.2 Ausencia de TLS y autenticación HTTP

**Estado actual.** El servidor se inicia con `server.listen()`
(`src/main.cpp:568-573`), que en `cpp-httplib` es HTTP plano. No hay
`ssl::Server`, no hay verificación de certificado de cliente, no hay API key y
no hay `Authorization` en ningún handler. La documentación lo declara
explícitamente: TLS y API key están previstos pero no implementados
(`docs/seguridad.md:16-25`, `60-113`). El valor por defecto de `host` es
`0.0.0.0` (`src/config/config.hpp:50-53`, `pulso.toml`), y el compose publica
`8080:8080` (`deploy/docker-compose.yml:20-25`). Si el archivo TOML no existe,
el agente no aborta: usa los valores por defecto, incluido `0.0.0.0`
(`docs/configuracion_agente.md:15`).

**Riesgos.**

- **Confidencialidad:** cualquier cliente que alcance el puerto lee métricas,
  historial, configuración, alertas y nombres de procesos.
- **Integridad:** sin TLS, un intermediario puede modificar respuestas o
  inyectar contenido en el camino hacia Prometheus o Grafana. No hay firmas ni
  códigos de integridad.
- **Suplantación:** no se distingue un consumidor legítimo de uno malicioso.
- **Bypass de controles:** si el operador añade autenticación solo en el proxy
  pero deja el puerto 8080 accesible, la autenticación se salta por completo.
- **DoS:** no hay rate limiting ni cuotas; los endpoints de historial y de
  procesos son costosos.
- **Monitoreo engañoso:** un atacante puede saturar el agente para cegar las
  alertas o intoxicar las series que ve el operador.

**Controles.**

1. **Inmediato:** escuchar en `127.0.0.1` y no publicar el puerto. En
   Kubernetes, `Service` tipo `ClusterIP` y `NetworkPolicy` que solo permita
   scrapers conocidos.
2. **Obligatorio si hay acceso remoto:** proxy reverso con TLS 1.2 o superior,
   autenticación (mTLS, OIDC o API key) y rate limiting. El agente no debe ser
   alcanzable directamente.
3. **Defensa en profundidad:** añadir autenticación en el agente cuando se
   implemente la hoja de ruta, no depender solo del proxy.
4. Limitar métodos a `GET`, deshabilitar endpoints no usados y aplicar
   timeouts de lectura/escritura.
5. No confiar en CORS como control de acceso: CORS protege lecturas desde
   navegadores, no impide que un cliente no navegador consulte el puerto.

**Verificación.**

```bash
# Confirmar que no hay TLS en el puerto del agente.
curl -k -sS --max-time 3 https://127.0.0.1:8080/health || true

# Confirmar la ausencia de autenticación en el estado actual.
curl -sS -o /dev/null -w '%{http_code}\n' http://127.0.0.1:8080/metrics   # 200

# Confirmar que el puerto no está publicado fuera de localhost.
ss -ltnp | grep ':8080'

# Verificar el control compensatorio: sin credenciales debe responder 401/403
# en el proxy, y el puerto directo debe estar bloqueado.
curl -sS -o /dev/null -w '%{http_code}\n' https://pulso.example/metrics
```

### 5.3 Inyección en `/history`

**Vectores evaluados.** Se revisaron inyección SQL, contaminación de
parámetros, desbordamiento de enteros, inyección de JSON/CRLF, traversal de
rutas e inyección de logs.

**Estado actual.**

- `handler_history.cpp` acepta solo `desde`, `hasta` y `limite`
  (`src/http/handler_history.cpp:54-62`). Cualquier otro parámetro devuelve
  `400`.
- Los tres valores se convierten con `std::from_chars` y se exige que se
  consuma todo el texto (`src/http/handler_history.cpp:11-24`); luego se
  validan rangos: `desde >= 0`, `hasta == 0` o `hasta >= desde`,
  `1 <= limite <= 10000` (`src/http/handler_history.cpp:71-92`).
- `Storage::history()` construye una cadena SQL con fragmentos **fijos** y
  enlaza `from`, `until` y `limit` con `query.bind()`
  (`src/storage/storage.cpp:238-256`). No concatena valores del usuario ni
  nombres de tabla/columna.
- `handler_alerts_history.cpp` aplica el mismo patrón para `limite` y `offset`
  (`src/http/handler_alerts_history.cpp:74-105`), y además cuenta duplicados en
  `req.target` (`:74-85`).

**Conclusión:** en el estado auditado **no se encontró una inyección SQL
explotable** en `/metrics/history`. La combinación de validación entera estricta
y parámetros enlazados es la mitigación correcta. Tampoco hay inyección de
cabeceras: el cuerpo se envía con `application/json` y nlohmann escapa los
caracteres de control; no se construyen rutas de archivo a partir de la query.

**Riesgo residual.**

| Vector | Estado | Riesgo residual |
|---|---|---|
| SQL clásica (`' OR 1=1`, `; DROP`) | Rechazada por `from_chars`; aunque pasara, iría como parámetro enlazado | Bajo |
| Desbordamiento de entero | `from_chars` falla con `out_of_range`; se devuelve `400` | Bajo |
| Contaminación de parámetros | `req.params.count(...) > 1` devuelve `400` | Bajo, pero depende del parser de `httplib`; conviene una prueba de regresión |
| JSON/CRLF | nlohmann escapa; `Content-Type` fijo | Bajo |
| Traversal de rutas | No se usa la query para rutas de archivo | Bajo |
| Inyección de logs | Los valores no se registran | Bajo |
| DoS por `limite=10000` | Se materializan hasta 10 000 snapshots y se serializa todo el JSON en memoria (`src/storage/storage.cpp:258-263`, `src/formatters/formatter_json.cpp:38-67`) | **Medio/Alto**: sin rate limit, varias peticiones concurrentes multiplican heap y CPU |
| DoS por rango amplio | `desde=0&hasta=0` consulta todo el histórico hasta el límite | **Medio**: compite con el sampler y la conexión SQLite |
| `offset` sin cota en `/alerts/history` | `offset` solo se valida `>= 0` (`src/http/handler_alerts_history.cpp:94-98`) | **Medio**: un offset enorme puede recorrer muchas filas antes de devolver |

**Controles.**

1. Mantener la validación entera y los parámetros enlazados; añadir pruebas
   de regresión con payloads de inyección y con parámetros duplicados.
2. Reducir el máximo operativo de `limite` o paginar la respuesta; no
   construir todo el JSON en memoria para rangos grandes.
3. Añadir rate limiting y cuotas por cliente en el proxy o en el agente.
4. Acotar `offset` y el rango temporal; documentar los límites.
5. Serializar el acceso a SQLite o usar una conexión por hilo; configurar un
   busy timeout explícito para que una consulta lenta no bloquee al sampler.
6. Monitorizar latencia, tamaño de respuesta y errores `SQLITE_BUSY`.

**Verificación.**

```bash
BASE=http://127.0.0.1:8080

# Intentos de inyección: deben devolver 400, nunca 200 ni un error SQL.
for q in \
  'limite=1%27%20OR%20%271%27%3D%271' \
  'desde=1%3B%20DROP%20TABLE%20snapshots' \
  'limite=1%20UNION%20SELECT%20NULL' \
  'desde=abc' \
  'desde=-1' \
  'limite=0' \
  'limite=10001'; do
  printf '%-45s -> ' "$q"
  curl -sS -o /dev/null -w '%{http_code}\n' "$BASE/metrics/history?$q"
done

# Parámetro duplicado: debe devolver 400.
curl -sS -o /dev/null -w '%{http_code}\n' \
  "$BASE/metrics/history?limite=1&limite=2"

# Coste del máximo permitido: medir tamaño y tiempo.
curl -sS -o /tmp/history-max.json -w 'status=%{http_code} bytes=%{size_download} time=%{time_total}\n' \
  "$BASE/metrics/history?desde=0&hasta=0&limite=10000"

# La base debe seguir íntegra después de las pruebas.
sqlite3 /ruta/a/chuspapulse.db 'PRAGMA integrity_check;'
```

### 5.4 Privilegios del agente

**Estado actual.**

| Despliegue | Control | Evidencia | Evaluación |
|---|---|---|---|
| systemd | Usuario y grupo `chuspapulse`; `NoNewPrivileges`, `ProtectSystem=strict`, `ProtectHome`, `CapabilityBoundingSet=` vacío, `SystemCallFilter=@system-service`, `UMask=0077` | `deploy/systemd/chuspapulse.service:9-45` | Perfil fuerte; el binario y el TOML deben ser root:grupo |
| Docker | `USER chuspapulse`; imagen final sin compiladores; solo `libsqlite3-0` | `Dockerfile:32-51` | Buen punto de partida; el operador puede usar `--user 0` |
| Kubernetes | `runAsNonRoot`, `runAsUser: 1000`, `allowPrivilegeEscalation: false`, `readOnlyRootFilesystem`, `drop: ALL`, seccomp `RuntimeDefault`, sin token de servicio | `deploy/k8s/daemonset.yaml:48-68` | Sólido; faltan `NetworkPolicy`, persistencia y verificación de imagen por digest |
| Compose | `USER` heredado de la imagen; publica el puerto; sin `read_only`, `cap_drop` ni límites | `deploy/docker-compose.yml:20-48` | Adecuado para demo, insuficiente para producción |
| Ejecución manual | Sin control; puede ser root | — | Riesgo alto; no debe usarse en producción |

**Riesgos.**

- **Ejecución como root:** un fallo en el parser TOML, en un colector o en una
  dependencia se convierte en compromiso del host. El agente solo necesita
  lectura de `/proc`; no requiere `CAP_SYS_ADMIN` ni `CAP_NET_ADMIN`
  (`docs/seguridad.md:38-51`).
- **Contenedor privilegiado:** `--privileged`, `hostPath`, `hostPID`, el socket
  de Docker o `--user 0` eliminan las barreras de la imagen y permiten acceso
  al nodo.
- **Montajes amplios:** un volumen con la base y la configuración en un
  directorio compartido permite que otro contenedor lea o altere el histórico.
- **Capacidades y seccomp ausentes en Compose:** el perfil por defecto del
  runtime es más amplio que el de Kubernetes.
- **Datos efímeros:** `emptyDir` en el DaemonSet elimina el histórico al
  reiniciar el Pod, lo que afecta la disponibilidad y la investigación de
  incidentes.

**Controles.**

1. Ejecutar siempre con un usuario dedicado sin shell y sin privilegios;
   verificar `id` antes de arrancar.
2. Mantener `NoNewPrivileges`, `CapabilityBoundingSet=` vacío, seccomp,
   `readOnlyRootFilesystem` y `drop: ALL`.
3. No usar `--privileged`, `--user 0`, `hostPath`, `hostPID` ni el socket de
   Docker. Si se necesita medir el nodo, evaluar un colector separado y
   documentar el cambio de frontera.
4. Montar solo el volumen de datos, con `0700` y propietario del servicio.
5. Aplicar `NetworkPolicy` y límites de recursos; usar un volumen persistente
   para el histórico.
6. Fijar la imagen por digest y verificar su firma/procedencia.

**Verificación.**

```bash
# systemd: el proceso no debe ser root y el perfil debe ser restrictivo.
systemctl show chuspapulse -p User -p Group -p NoNewPrivileges
systemd-analyze security chuspapulse.service

# Docker: el usuario efectivo no debe ser root.
docker inspect --format '{{.Config.User}}' chuspapulse:0.1.0
docker run --rm --entrypoint id chuspapulse:0.1.0

# Kubernetes: no debe haber privileged, hostPID, hostNetwork ni hostPath.
kubectl get daemonset chuspapulse -o yaml \
  | grep -E 'privileged|hostPID|hostNetwork|hostPath|runAsUser|allowPrivilegeEscalation'

# Permisos de configuración y base.
stat -c '%a %U:%G %n' /etc/chuspapulse/pulso.toml /var/lib/chuspapulse/chuspapulse.db
```

## 6. Matriz de riesgos

La probabilidad y el impacto se definen en la sección 2.4. "Condicionado"
significa que el nivel depende de que el puerto sea alcanzable o de que el
operador haya relajado el despliegue.

| ID | Riesgo | Componente | Prob. | Impacto | Nivel | Prioridad |
|---|---|---|---|---|---|---|
| R-01 | HTTP sin autenticación expone toda la telemetría | HTTP | Alta | Alto | **Alto** (Crítico si se expone a Internet) | P0 |
| R-02 | HTTP sin TLS permite lectura y modificación en tránsito | HTTP | Alta | Alto | **Alto** (Crítico si se expone a Internet) | P0 |
| R-03 | `/config` facilita fingerprinting, puede filtrar campos futuros y muestra una instantánea incoherente por la carrera con `SIGHUP` | HTTP / config | Media | Medio | **Medio** | P1 |
| R-04 | `/metrics/history` agota CPU/heap con `limite=10000` y sin rate limit | HTTP / SQLite | Media | Alto | **Alto** | P1 |
| R-05 | `/alerts/history` con `offset` enorme recorre muchas filas | HTTP / SQLite | Media | Medio | **Medio** | P1 |
| R-06 | `/processes/top` revela nombres de procesos y recorre `/proc` por petición | HTTP / colectores | Media | Alto | **Alto** | P1 |
| R-07 | Conexión SQLite compartida sin mutex: contención, pérdida de snapshots o caída | SQLite | Alta | Alto | **Alto** | P1 |
| R-08 | Base y configuración legibles o escribibles por terceros | SQLite / config | Media | Alto | **Alto** | P1 |
| R-09 | Configuración alterable: host, puerto, ruta DB o umbrales | Config | Media | Alto | **Alto** | P1 |
| R-10 | Agente ejecutado como root o con privilegios ampliados | Despliegue | Baja | Crítico | **Alto** | P0 |
| R-11 | Contenedor privilegiado o con montajes del host | Docker / K8s | Baja | Crítico | **Alto** | P0 |
| R-12 | Cadena de suministro con etiquetas mutables y sin firma | Build / Docker | Media | Alto | **Alto** | P1 |
| R-13 | Pérdida de histórico por volumen efímero o disco lleno | SQLite / K8s | Media | Medio | **Medio** | P2 |
| R-14 | Sin logs de acceso ni atribución de cambios | HTTP / config | Alta | Bajo | **Medio** | P2 |
| R-15 | Futuros secretos en TOML o variables de entorno visibles | Config / Docker | Media | Alto | **Alto** (preventivo) | P1 |
| R-16 | Inyección SQL residual en `/metrics/history` | HTTP / SQLite | Baja | Crítico | **Bajo** (mitigado) | P2 |
| R-17 | Inyección de nombres de procesos en dashboards o análisis | Colectores | Media | Bajo | **Bajo** | P2 |

### 6.1 Mapa de calor

| Impacto \ Probabilidad | Baja | Media | Alta |
|---|---|---|---|
| **Crítico** | R-10, R-11, R-16 (mitigado) | — | — |
| **Alto** | — | R-04, R-06, R-07, R-08, R-09, R-12, R-15 | R-01, R-02 |
| **Medio** | — | R-03, R-05, R-13 | — |
| **Bajo** | — | R-17 | R-14 |

El nivel residual se consulta en la tabla anterior. Las filas con impacto
`Crítico` exigen control incluso con probabilidad baja.

## 7. Matriz priorizada de mitigaciones

Cada mitigación es concreta y tiene una verificación observable. Las que
requieren cambios de código se marcan como tales; las demás son controles de
despliegue o de operación.

### 7.1 P0: antes de exponer el servicio

| ID | Mitigación | Riesgos | Tipo | Verificación |
|---|---|---|---|---|
| M-01 | Escuchar en `127.0.0.1` por defecto o aplicar firewall/`NetworkPolicy` de denegación por defecto | R-01, R-02, R-06 | Configuración / red | `ss -ltnp \| grep 8080`; un cliente externo no debe conectar |
| M-02 | Poner el agente detrás de un proxy con TLS 1.2+, autenticación y rate limiting; bloquear el puerto directo | R-01, R-02, R-04 | Despliegue | Sin credenciales el proxy responde `401/403`; el puerto directo no responde |
| M-03 | Ejecutar siempre como usuario dedicado, sin capabilities y con `NoNewPrivileges=yes` | R-10, R-11 | Despliegue | `id`; `systemd-analyze security`; `docker inspect`; `kubectl` sin `privileged` |
| M-04 | Configuración `0640` root:grupo y base/directorio `0600`/`0700` | R-08, R-09 | Sistema de archivos | `stat -c '%a %U:%G %n'`; un usuario no confiable no puede leer ni escribir |
| M-05 | Fijar imagen por digest y dependencias por commit SHA; firmar y escanear | R-12 | Build / cadena de suministro | `docker inspect --format '{{index .RepoDigests 0}}'`; `grep -n GIT_TAG cmake/Dependencies.cmake`; `trivy image` |
| M-06 | No ejecutar con `--privileged`, `--user 0`, `hostPath`, `hostPID` ni socket de Docker | R-10, R-11 | Despliegue | `kubectl get ... -o yaml \| grep -E 'privileged\|hostPID\|hostPath'`; `docker inspect` |

### 7.2 P1: siguiente iteración

| ID | Mitigación | Riesgos | Tipo | Verificación |
|---|---|---|---|---|
| M-07 | Convertir `/config` en una lista blanca inmutable y deshabilitarlo si no se usa | R-03 | Código / proxy | `/config` solo devuelve las cinco claves; el proxy puede devolver `404/403` |
| M-08 | Reducir `limite` máximo o paginar `/metrics/history`; acotar `offset` en alertas | R-04, R-05 | Código | Pruebas con `limite=10000` y `offset` enorme; tamaño y latencia acotados |
| M-09 | Añadir rate limiting, timeouts y límites de cuerpo en el proxy | R-04, R-06 | Proxy | `429` al superar la cuota; timeout configurado; respuesta `413` para cuerpos grandes |
| M-10 | Cachear o precalcular `/processes/top`; limitar y sanear nombres de procesos | R-06, R-17 | Código | Varias peticiones no repiten el recorrido completo; los nombres se truncan/escapan |
| M-11 | Serializar el acceso a SQLite o usar una conexión por hilo; configurar busy timeout | R-07 | Código | Prueba de estrés con sampler y HTTP concurrentes; sin `SQLITE_BUSY` no controlado |
| M-12 | Validar que `ruta_db` y `host` sean valores permitidos; rechazar archivos/directorios escribibles por terceros | R-08, R-09 | Código / arranque | El agente falla al arrancar con una ruta fuera del directorio permitido o con permisos inseguros |
| M-13 | Añadir logs de acceso y de cambios de configuración con IP, ruta, estado y hash, sin secretos | R-14 | Código / proxy | Una petición deja una línea con IP, endpoint y estado; el TOML registra su hash |
| M-14 | Aplicar `NetworkPolicy`, límites de recursos y volumen persistente en Kubernetes | R-06, R-11, R-13 | K8s | `kubectl get networkpolicy`; `resources` definidos; PVC montado en `/data` |
| M-15 | Gestionar futuros secretos con archivos `0600` o un almacén de secretos, no con variables de entorno ni `/config` | R-15 | Diseño | `grep` de secretos en imagen, entorno y respuesta de `/config`; debe estar vacío |

### 7.3 P2: endurecimiento continuo

| ID | Mitigación | Riesgos | Tipo | Verificación |
|---|---|---|---|---|
| M-16 | Añadir pruebas de regresión de inyección y de parámetros duplicados en `/metrics/history` y `/alerts/history` | R-16 | Pruebas | `ctest` incluye payloads de SQL, negativos, desbordamientos y duplicados |
| M-17 | Verificar `PRAGMA integrity_check` y restaurar backups periódicamente | R-08, R-13 | Operación | `sqlite3 ... 'PRAGMA integrity_check;'` devuelve `ok`; restore probado |
| M-18 | Documentar los límites operativos y el modelo de exposición en el runbook | R-01 a R-17 | Documentación | Checklist de producción enlazado y revisado antes de cada despliegue |
| M-19 | Revisar el modelo ante cambios de superficie: nuevos endpoints, auth/TLS, `hostPID`, secretos o dependencias | Todos | Proceso | Revisión obligatoria en el PR que cambie la superficie |

## 8. Plan de verificación

Los comandos siguientes son de solo lectura o de laboratorio. Se ejecutan desde
la raíz del repositorio y no modifican archivos del proyecto.

### 8.1 Exposición de red

```bash
# Puertos en escucha y proceso propietario.
ss -ltnp | grep ':8080' || true

# En un host remoto, el puerto no debe ser alcanzable.
curl -sS --max-time 3 http://IP_DEL_AGENTE:8080/health || echo 'bloqueado'
```

### 8.2 TLS y autenticación

```bash
# Sin TLS, esta petición debe fallar.
curl -k -sS --max-time 3 https://127.0.0.1:8080/health || true

# En el estado actual, sin credenciales devuelve 200. Es la línea base.
curl -sS -o /dev/null -w '%{http_code}\n' http://127.0.0.1:8080/metrics

# Con el proxy configurado, sin credenciales debe devolver 401/403.
curl -sS -o /dev/null -w '%{http_code}\n' https://pulso.example/metrics

# El puerto directo debe estar bloqueado desde fuera de localhost.
curl -sS --max-time 3 http://IP_DEL_AGENTE:8080/metrics || echo 'bloqueado'
```

### 8.3 `/config`

```bash
curl -fsS http://127.0.0.1:8080/config | jq 'keys'
curl -fsS http://127.0.0.1:8080/config \
  | jq 'has("ruta_db") or has("host") or has("umbrales")'
```

Resultado esperado: las cinco claves `interval_ms`, `http_port`, `log_level`,
`output_format` y `version`; el segundo comando devuelve `false`.

### 8.4 Inyección y abuso de `/history`

```bash
BASE=http://127.0.0.1:8080

for q in \
  'limite=1%27%20OR%20%271%27%3D%271' \
  'desde=1%3B%20DROP%20TABLE%20snapshots' \
  'limite=1%20UNION%20SELECT%20NULL' \
  'desde=abc' \
  'desde=-1' \
  'limite=0' \
  'limite=10001'; do
  printf '%-45s -> ' "$q"
  curl -sS -o /dev/null -w '%{http_code}\n' "$BASE/metrics/history?$q"
done

curl -sS -o /dev/null -w '%{http_code}\n' \
  "$BASE/metrics/history?limite=1&limite=2"

curl -sS -o /tmp/history-max.json \
  -w 'status=%{http_code} bytes=%{size_download} time=%{time_total}\n' \
  "$BASE/metrics/history?desde=0&hasta=0&limite=10000"

sqlite3 /ruta/a/chuspapulse.db 'PRAGMA integrity_check;'
```

Resultado esperado: `400` para todos los payloads inválidos y para el
duplicado; `200` solo para el máximo permitido, con tamaño y tiempo medidos;
`integrity_check` devuelve `ok`.

### 8.5 Permisos y despliegue

```bash
# Configuración y base.
stat -c '%a %U:%G %n' /etc/chuspapulse/pulso.toml
stat -c '%a %U:%G %n' /var/lib/chuspapulse/chuspapulse.db

# systemd.
systemctl show chuspapulse -p User -p Group -p NoNewPrivileges
systemd-analyze security chuspapulse.service

# Docker.
docker inspect --format '{{.Config.User}}' chuspapulse:0.1.0
docker run --rm --entrypoint id chuspapulse:0.1.0

# Kubernetes: revisar privilegios y montajes.
kubectl get daemonset chuspapulse -o yaml \
  | grep -E 'privileged|hostPID|hostNetwork|hostPath|allowPrivilegeEscalation|runAsNonRoot'
```

### 8.6 Dependencias y cadena de suministro

```bash
# Etiquetas y commits usados por FetchContent.
grep -n 'GIT_TAG\|GIT_REPOSITORY' cmake/Dependencies.cmake

# Digest de la imagen desplegada.
docker inspect --format '{{index .RepoDigests 0}}' chuspapulse:0.1.0

# Escaneo sugerido, si la herramienta está disponible.
trivy image chuspapulse:0.1.0
# o, para el árbol de fuentes:
osv-scanner -r .
```

## 9. Riesgo residual y criterios de aceptación

### 9.1 Riesgo residual

- Mientras TLS y autenticación no estén implementados en el agente, el riesgo
  R-01/R-02 solo se reduce con segmentación de red y un proxy. Ese control es
  obligatorio, no opcional.
- La inyección SQL en `/metrics/history` está mitigada, pero el endpoint sigue
  siendo un vector de agotamiento de recursos. La mitigación es de
  disponibilidad, no de confidencialidad.
- Los permisos de configuración, base y volumen dependen del operador. El
  código no los verifica.
- La cadena de suministro sigue siendo mutable hasta que se fijen digests y
  commits SHA.
- El modelo debe revisarse cuando cambie la superficie: nuevos endpoints,
  autenticación, TLS, secretos, colectores con `hostPID`, privilegios de
  contenedor o dependencias.

### 9.2 Correspondencia con los criterios del issue

- [x] Existe `security/modelo-amenazas.md` con activos, fronteras de confianza
  y análisis STRIDE completo para CLI, configuración TOML/env, HTTP, SQLite,
  colectores y Docker (secciones 3 y 4).
- [x] Se cubre la exposición de `/config` (sección 5.1).
- [x] Se cubre la ausencia de TLS y autenticación HTTP (sección 5.2).
- [x] Se cubre la inyección en `/history`, incluida la conclusión de que la
  inyección SQL está mitigada y el riesgo residual es de disponibilidad
  (sección 5.3).
- [x] Se cubren los privilegios del agente y del contenedor (sección 5.4).
- [x] Se incluye una matriz priorizada de mitigaciones concretas y verificables
  (secciones 6 y 7).
- [x] No se modifica ningún archivo fuera de
  `security/modelo-amenazas.md`.

## 10. Referencias

### 10.1 Código y documentación del proyecto

- `src/main.cpp`: rutas HTTP, arranque del servidor, ciclo de `SIGHUP` y
  apagado.
- `src/config/config.cpp` y `src/config/config.hpp`: carga TOML, variables de
  entorno, validación y valores por defecto.
- `src/http/handler_config.cpp`, `src/http/handler_history.cpp`,
  `src/http/handler_alerts_history.cpp`, `src/http/handler_alerts.cpp`.
- `src/storage/storage.cpp`, `src/storage/storage.hpp`,
  `src/storage/schema.cpp`.
- `src/alertas/gestor_alertas.cpp`, `src/alertas/gestor_alertas.hpp`.
- `src/collectors/`, `src/platform/linux/`.
- `Dockerfile`, `deploy/systemd/chuspapulse.service`,
  `deploy/k8s/daemonset.yaml`, `deploy/docker-compose.yml`,
  `deploy/helm/values.yaml`, `deploy/ansible/playbook-chuspapulse.yml`.
- `cmake/Dependencies.cmake`.
- `docs/seguridad.md`, `docs/seguridad-checklist.md`,
  `docs/checklist-produccion.md`, `docs/configuracion_agente.md`,
  `docs/api.md`, `docs/roadmap.md`.

### 10.2 Referencias externas

- STRIDE: Microsoft, "The STRIDE Threat Model".
- OWASP ASVS 4.0: autenticación, validación de entrada, configuración y
  despliegue.
- OWASP Top 10: A01 control de acceso, A02 fallos criptográficos, A03
  inyección, A05 configuración incorrecta, A06 componentes vulnerables.
- SQLite: `PRAGMA integrity_check`, WAL y seguridad del archivo.
- cpp-httplib v0.15.3: servidor HTTP y límites de conexión.
- NIST SP 800-190: seguridad de contenedores.
- CIS Benchmarks para Docker, Kubernetes y Linux, según el entorno.
