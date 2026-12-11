# Capítulo 4. Configuración con pulso.toml y variables de entorno

## Propósito y qué aprenderás en este capítulo

ChuspaPulse se configura con un archivo de texto llamado `pulso.toml` y, si lo necesitas, con variables de entorno. En este capítulo aprenderás a decidir en qué puerto escucha el agente, cada cuántos segundos mide tu equipo, dónde guarda su base de datos y a partir de qué porcentajes lanza una alerta.

Al terminar sabrás:

- Dónde busca ChuspaPulse su archivo de configuración y qué pasa si no lo encuentra.
- Qué hace cada sección de `pulso.toml` (`[general]`, `[http]`, `[sampler]`, `[storage]` y `[alertas]`).
- Qué variables de entorno `CHUSPAPULSE_*` existen y cuándo conviene usarlas.
- Qué valor gana cuando el mismo dato aparece en varios lugares (orden de precedencia).
- Cómo comprobar la configuración que cargó el agente.
- Cómo pedirle al agente que vuelva a leer el archivo con `SIGHUP` y qué campos exigen reiniciarlo.

**Requisitos previos**

- ChuspaPulse compilado y funcionando (ver el [capítulo 1](../01-instalacion-linux-windows-docker/README.md) y el [capítulo 2](../02-primeros-pasos-y-modo-once/README.md)).
- Docker instalado y en marcha (los ejemplos de este capítulo usan Docker) o, si prefieres no usarlo, ChuspaPulse compilado en Linux o WSL. La recarga con `SIGHUP` no existe en Windows nativo.
- La imagen `chuspapulse:latest`, que se construye con el `Dockerfile` del repositorio.
- Un editor de texto y `curl` instalado.

> **Nota:** los valores de los ejemplos (puertos, horas, números de proceso) son de una prueba concreta. En tu equipo serán distintos.

## Explicación detallada paso a paso

### Antes de empezar: cómo se ejecutan los ejemplos de este capítulo

Todos los ejemplos y capturas usan un contenedor de Docker llamado `pulse-config`, que lee su configuración de un archivo `pulso.toml` guardado en una carpeta de tu equipo (`~/cfg-prueba` en los ejemplos).

1. Crea la carpeta de trabajo y entra en ella:

```bash
mkdir -p ~/cfg-prueba
cd ~/cfg-prueba
```

2. Crea el archivo `pulso.toml` (su contenido está en el paso 2).
3. Arranca el contenedor. En Linux, macOS o WSL:

```bash
docker run -d --name pulse-config -p 8081:8081 -v "$(pwd):/etc/pulso" chuspapulse:latest --config /etc/pulso/pulso.toml
```

En Git Bash de Windows, usa este comando equivalente (evita que Git Bash cambie la ruta `/etc/pulso`):

```bash
MSYS_NO_PATHCONV=1 docker run -d --name pulse-config -p 8081:8081 -v "$(pwd -W):/etc/pulso" chuspapulse:latest --config /etc/pulso/pulso.toml
```

Qué significa cada parte:

| Parte del comando | Para qué sirve |
| :--- | :--- |
| `-d` | Deja el contenedor funcionando en segundo plano |
| `--name pulse-config` | Le da un nombre fácil de recordar |
| `-p 8081:8081` | Hace accesible el puerto 8081 del agente desde tu equipo (`http://localhost:8081`) |
| `-v ...:/etc/pulso` | Comparte tu carpeta con el contenedor. Se comparte la **carpeta** y no solo el archivo, para que el agente vea los cambios que hagas en `pulso.toml` |
| `chuspapulse:latest` | La imagen del agente |
| `--config /etc/pulso/pulso.toml` | Le indica al agente qué archivo leer (la ruta es la que ve el contenedor) |

Comandos que se usan en todo el capítulo:

| Para hacer esto | Comando |
| :--- | :--- |
| Ver lo que escribe el agente | `docker logs pulse-config` |
| Enviar `SIGHUP` | `docker kill --signal=HUP pulse-config` |
| Reiniciar el agente | `docker restart pulse-config` |
| Borrar el contenedor al terminar | `docker rm -f pulse-config` |

> **Si no usas Docker:** con ChuspaPulse compilado en Linux o WSL, ejecuta `./build/bin/chuspapulse --config pulso.toml` desde la carpeta de trabajo, envía `SIGHUP` con `pkill -HUP chuspapulse` y reinicia con `Ctrl+C` y volviendo a arrancarlo. Lo demás es igual.

### Paso 1. Dónde busca ChuspaPulse el archivo de configuración

Al arrancar en modo continuo, el agente busca su configuración así:

1. Si lo ejecutas con `--config mi-config.toml`, usa ese archivo. Si el archivo no existe, el agente se detiene con el mensaje `Error: el archivo de configuracion no existe: mi-config.toml`.
2. Si no usas `--config`, busca primero `chuspapulse.toml` y, si no existe, `pulso.toml`. Los dos nombres se buscan **en la carpeta desde la que arrancas el agente**, no en la carpeta del programa.
3. Si no encuentra ningún archivo, **arranca igual con los valores por defecto**, sin avisar de que falta el archivo.

> **Importante:** para saber qué configuración está usando realmente el agente, mira siempre las primeras líneas del log al arrancar (paso 4).

### Paso 2. Las secciones de `pulso.toml`

El archivo se divide en secciones, cada una entre corchetes. Todas las claves son opcionales: la que no escribas toma su valor por defecto.

**`[general]`: registro de mensajes y formato de salida**

| Clave | Qué hace | Valores admitidos | Por defecto |
| :--- | :--- | :--- | :--- |
| `nivel_log` | Cuánto detalle escribe el agente en el log | `"debug"`, `"info"`, `"warn"` o `"error"` | `"info"` |
| `output_format` | Formato de salida del modo `--once` cuando no pasas `--format` | `"json"`, `"csv"`, `"prometheus"` o `"text"` | `"json"` |

**`[http]`: servidor web del agente**

| Clave | Qué hace | Valores admitidos | Por defecto |
| :--- | :--- | :--- | :--- |
| `host` | Dirección en la que escucha. `0.0.0.0` acepta conexiones desde cualquier red; `127.0.0.1` solo desde tu propio equipo | Una dirección IP, entre comillas | `"0.0.0.0"` |
| `puerto` | Puerto del servidor | Entero entre 1 y 65535, **sin comillas** | `8080` |

**`[sampler]`: cada cuánto mide el agente**

| Clave | Qué hace | Valores admitidos | Por defecto |
| :--- | :--- | :--- | :--- |
| `intervalo_segundos` | Segundos entre una medición y la siguiente | Entero mayor que 0 (se recomienda entre 5 y 60) | `10` |

**`[storage]`: base de datos**

| Clave | Qué hace | Valores admitidos | Por defecto |
| :--- | :--- | :--- | :--- |
| `ruta_db` | Archivo SQLite donde se guardan las mediciones. Si es relativa, se crea en la carpeta desde la que arrancas el agente | Una ruta, entre comillas | `"chuspapulse.db"` |

**`[alertas]`: umbrales**

| Clave | Qué hace | Valores admitidos | Por defecto |
| :--- | :--- | :--- | :--- |
| `cpu_max` | Porcentaje de CPU a partir del cual se genera una alerta | Número entre 0 y 100 | `80.0` |
| `ram_max` | Porcentaje de RAM a partir del cual se genera una alerta | Número entre 0 y 100 | `85.0` |
| `disco_max` | Porcentaje de disco a partir del cual se genera una alerta | Número entre 0 y 100 | `90.0` |

> **Nombres alternativos:** el agente también acepta las secciones `[servidor]` (en lugar de `[http]`) y `[umbrales]` (en lugar de `[alertas]`), y las claves `nivel_log` y `output_format` escritas al comienzo del archivo, fuera de toda sección. Si el mismo dato aparece de las dos formas, **prevalece** el de `[http]`, `[alertas]` y `[general]`. Para no confundirte, usa siempre los nombres de las tablas de arriba.

Ejemplo de un `pulso.toml` editado (el que se usa en este capítulo):

```toml
[general]
nivel_log = "info"

[http]
host = "0.0.0.0"
puerto = 8081

[sampler]
intervalo_segundos = 5

[storage]
ruta_db = "chuspapulse.db"

[alertas]
cpu_max = 70.0
ram_max = 80.0
disco_max = 90.0
```

![Terminal mostrando el comando cat pulso.toml con las secciones general, http, sampler, storage y alertas ya editadas](./captura-01-pulso-toml-editado.png)

**Qué ves en la captura 1:** el comando `cat pulso.toml` ejecutado en la carpeta `cfg-prueba`. Debajo aparecen las cinco secciones con los valores cambiados respecto a los de fábrica: `nivel_log = "info"`, `puerto = 8081` (en vez de 8080), `intervalo_segundos = 5` (en vez de 10) y los umbrales `cpu_max = 70.0`, `ram_max = 80.0` y `disco_max = 90.0`.

> **Cuidado con las comillas:** los textos (`host`, `ruta_db`, `nivel_log`) van **entre comillas**; los números (`puerto`, `intervalo_segundos`, los umbrales) van **sin comillas**.

### Paso 3. Variables de entorno

Una variable de entorno te permite cambiar un dato sin tocar el archivo. Es muy útil en Docker o cuando quieres probar un valor rápidamente.

| Variable | Equivale a | Valores admitidos |
| :--- | :--- | :--- |
| `CHUSPAPULSE_SERVIDOR_HOST` | `host` de `[http]` | Una dirección IP |
| `CHUSPAPULSE_SERVIDOR_PUERTO` | `puerto` de `[http]` | Entero entre 1 y 65535, solo dígitos |
| `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS` | `intervalo_segundos` de `[sampler]` | Entero mayor que 0, solo dígitos (sin `s`, `min` ni decimales) |
| `CHUSPAPULSE_STORAGE_RUTA_DB` | `ruta_db` de `[storage]` | Una ruta |
| `CHUSPAPULSE_NIVEL_LOG` | `nivel_log` de `[general]` | `debug`, `info`, `warn` o `error` |
| `CHUSPAPULSE_OUTPUT_FORMAT` | `output_format` de `[general]` | `json`, `csv`, `prometheus` o `text` |

Los umbrales de `[alertas]` **no** tienen variable de entorno: solo se cambian en el archivo.

Para usar una variable solo en un arranque, escríbela delante del comando:

```bash
CHUSPAPULSE_SERVIDOR_PUERTO=8090 ./build/bin/chuspapulse
```

Si el valor de una variable no es válido, el agente no arranca y explica el motivo. Por ejemplo, con `CHUSPAPULSE_SERVIDOR_PUERTO=abc`:

```text
[chuspapulse] Error al cargar configuracion: Valor inválido para puerto: 'abc' (debe ser un entero entre 1 y 65535)
```

### Paso 4. Orden de precedencia y cómo comprobar lo que cargó el agente

Cuando un dato aparece en varios lugares, gana el de mayor prioridad:

| Prioridad | Origen | Aplica a |
| :---: | :--- | :--- |
| 1 (la más alta) | Opción `--interval` en la línea de comandos (en **milisegundos**) | Solo al intervalo de muestreo |
| 2 | Variable de entorno `CHUSPAPULSE_*` | Los seis datos de la tabla del paso 3 |
| 3 | Archivo `pulso.toml` (o el indicado con `--config`) | Todos los datos |
| 4 (la más baja) | Valor por defecto del programa | Todos los datos |

**Cómo comprobar la configuración que se cargó.** Hay dos formas:

1. **El log de arranque.** Las primeras líneas muestran el puerto, la base de datos, los umbrales y el intervalo de muestreo realmente en uso.
2. **La ruta `/config`**, que devuelve los datos principales en formato JSON:

```bash
curl -s http://localhost:8081/config
```

```text
{"interval_ms":5000,"http_port":8081,"log_level":"info","output_format":"json","version":"0.1.0"}
```

![Terminal con el log de arranque de ChuspaPulse (puerto 8081, umbrales 70, 80 y 90, intervalo de 5000 ms) y la respuesta del comando curl a /config](./captura-02-arranque-configuracion.png)

**Qué ves en la captura 2:**

- Arriba, el comando `docker logs pulse-config`, que muestra lo que escribió el agente al arrancar. Las líneas `[INFO]` confirman la configuración cargada: `Puerto: 8081`, `Base de datos: chuspapulse.db`, los umbrales `CPU=70.000000%`, `RAM=80.000000%` y `Disco=90.000000%`, y `Intervalo de muestreo: 5000 ms` (5 segundos). La última línea informativa dice `Servidor HTTP escuchando en 0.0.0.0:8081`.
- Las líneas `[WARN] temp_collector` y `Fuente de bateria no disponible` se repiten cada 5 segundos. Son normales: indican que el equipo o el contenedor no tiene sensor de temperatura ni batería. No tienen relación con la configuración.
- Abajo, `curl -s http://localhost:8081/config` devuelve `"interval_ms":5000` y `"http_port":8081`, los mismos valores del archivo.

> **Atención con `--interval`:** esta opción cambia el muestreo real, pero **`/config` no la refleja**. Por ejemplo, con `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=30` y `--interval 2000`, el log dice `Intervalo de muestreo: 2000 ms` (el valor que se usa) mientras `/config` muestra `"interval_ms":30000`. Ante la duda, confía en el log de arranque.

### Paso 5. Recargar la configuración con SIGHUP

`SIGHUP` es un aviso que se le envía al programa mientras corre. Con ChuspaPulse sirve para que **vuelva a leer el archivo de configuración y compruebe que es válido**, sin detenerse. Enviar `SIGHUP` **no** cierra el programa: solo le manda el aviso.

**Cómo enviarlo**

Si el agente corre en Docker, como en los ejemplos de este capítulo:

```bash
docker kill --signal=HUP pulse-config
```

Aunque el comando se llama `kill`, aquí solo envía el aviso y no detiene el contenedor. Docker responde escribiendo el nombre del contenedor (`pulse-config`). Consulta el nombre del tuyo con `docker ps`.

Si el agente corre directamente en Linux o WSL:

```bash
pkill -HUP chuspapulse
```

También puedes indicar el número de proceso: primero búscalo con `pgrep chuspapulse` y luego usa `kill -HUP 12345`, reemplazando `12345` por el número que mostró `pgrep`.

**Qué responde el agente.** Escribe en el log una de estas tres respuestas:

| Situación | Línea que aparece en el log |
| :--- | :--- |
| El archivo es válido y no cambió nada | `[INFO] Configuracion recargada y valida: sin cambios.` |
| El archivo es válido y cambiaron datos | `[WARN] Configuracion recargada y valida. Campos modificados que requieren reiniciar el agente: ...` (con la lista de campos) |
| El archivo tiene un error | `[ERROR] No se pudo recargar la configuracion: ... Se conserva la configuracion activa.` |

En todos los casos aparece antes la línea `[INFO] SIGHUP recibido: recargando configuracion desde ...` con la ruta del archivo (en los ejemplos con Docker, `/etc/pulso/pulso.toml`).

Un ejemplo de la tercera respuesta, con `cpu_max = 150.0` en el archivo:

```text
[ERROR] No se pudo recargar la configuracion: Valor inválido para cpu_max: 150.000000 (debe estar entre 0.0 y 100.0). Se conserva la configuracion activa.
```

**Qué campos requieren reinicio.** En esta versión, **todos**. `SIGHUP` valida el archivo, pero el servidor HTTP, la base de datos, el intervalo de muestreo, el nivel de log y los umbrales siguen con los valores con los que arrancó el agente hasta que lo reinicies:

| Campo del archivo | Nombre que aparece en el log | ¿Requiere reiniciar? |
| :--- | :--- | :---: |
| `host` de `[http]` | `servidor.host` | Sí |
| `puerto` de `[http]` | `servidor.puerto` | Sí |
| `intervalo_segundos` de `[sampler]` | `sampler.intervalo_segundos` | Sí |
| `ruta_db` de `[storage]` | `storage.ruta_db` | Sí |
| `cpu_max` de `[alertas]` | `umbrales.cpu_max` | Sí |
| `ram_max` de `[alertas]` | `umbrales.ram_max` | Sí |
| `disco_max` de `[alertas]` | `umbrales.disco_max` | Sí |
| `nivel_log` de `[general]` | `nivel_log` | Sí |
| `output_format` de `[general]` | `output_format` | Sí |

Entonces, `SIGHUP` es útil para **comprobar que tu archivo editado es correcto antes de reiniciar**. Si el agente responde `Se conserva la configuracion activa`, corrige el archivo antes de reiniciar; si no, el agente no arrancaría.

Dos detalles importantes:

- Después de un `SIGHUP` válido, la ruta `/config` ya muestra los valores nuevos, **aunque el agente todavía no los esté usando**. Para saber qué está aplicando de verdad, fíjate en el log de arranque después de reiniciar (paso 6).
- Las variables de entorno del proceso siguen mandando: si un dato está fijado por una variable `CHUSPAPULSE_*`, cambiarlo en el archivo no tiene efecto, ni al recargar ni al reiniciar (salvo que cambies o quites la variable).

En la demostración de este capítulo se cambian dos datos del archivo: el intervalo pasa de `5` a `20` segundos y el umbral de CPU pasa de `70.0` a `60.0`.

![Terminal con el cambio del archivo pulso.toml, el envío de SIGHUP a ChuspaPulse, las líneas del log con los campos modificados y la respuesta de /config con interval_ms 20000](./captura-03-log-sighup.png)

**Qué ves en la captura 3:**

- Primero, el comando `sed` que edita `pulso.toml`, y `grep` muestra las dos líneas ya cambiadas: `intervalo_segundos = 20` y `cpu_max = 60.0`.
- Después, `docker kill --signal=HUP pulse-config`. Docker responde con el nombre del contenedor, `pulse-config`. Luego `sleep 2` espera dos segundos.
- A continuación, `docker logs --since 1m pulse-config 2>&1 | grep -E "SIGHUP|Configuracion"` muestra solo las líneas del log relacionadas con la recarga:
  - `[INFO] SIGHUP recibido: recargando configuracion desde /etc/pulso/pulso.toml` confirma que el agente recibió el aviso y qué archivo leyó dentro del contenedor.
  - `[WARN] Configuracion recargada y valida. Campos modificados que requieren reiniciar el agente: sampler.intervalo_segundos, umbrales.cpu_max` indica que el archivo es correcto y que cambiaron dos datos: el intervalo y el umbral de CPU.
- Al final, `curl -s http://localhost:8081/config` devuelve `"interval_ms":20000`, el valor nuevo leído del archivo. Recuerda que el agente todavía **no** lo está usando: eso solo ocurre tras reiniciar.

### Paso 6. Aplicar los cambios: reiniciar el agente

Para que los cambios se apliquen, detén el agente y vuelve a arrancarlo:

- Si usas Docker: `docker restart pulse-config`. El contenedor vuelve a leer el archivo `pulso.toml` de tu carpeta.
- Si lo ejecutas en una terminal: pulsa `Ctrl+C` y arráncalo de nuevo.

Después, comprueba el log de arranque y `/config` como en el paso 4. Con el ejemplo de la captura 3, el comando es:

```bash
docker restart pulse-config
sleep 4
docker logs --since 15s pulse-config 2>&1 | grep -E "Intervalo|Umbrales|escuchando"
curl -s http://localhost:8081/config
```

![Terminal con el reinicio del contenedor, el log de arranque con intervalo de 20000 ms y umbral de CPU de 60, y la respuesta de /config](./captura-04-reinicio-aplica-cambios.png)

**Qué ves en la captura 4:**

- El comando `docker restart pulse-config`, que reinicia el agente, y `sleep 4`, que espera cuatro segundos a que arranque.
- Las líneas del log de arranque ya con los valores nuevos: `GestorAlertas activo -> Umbrales: CPU=60.000000%, RAM=80.000000%, Disco=90.000000%` (antes era `CPU=70.000000%`), `Intervalo de muestreo: 20000 ms` (antes `5000 ms`) y `Servidor HTTP escuchando en 0.0.0.0:8081`.
- La respuesta de `/config`, con `"interval_ms":20000`.

Esto demuestra la diferencia entre los dos pasos: `SIGHUP` solo comprueba que el archivo es válido, y el **reinicio** es lo que aplica los cambios.

> **Por qué en esta demostración no se cambia `nivel_log`:** si lo pones en `warn` o `error`, el agente deja de escribir las líneas informativas de arranque (`Puerto`, `Intervalo`, `Umbrales`) y no podrías comprobar en el log que el reinicio aplicó los cambios. En ese caso, solo podrías verificarlo con `/config`.

## Ejemplos completos de principio a fin

Los tres ejemplos usan Docker, como se explica en [Antes de empezar](#antes-de-empezar-cómo-se-ejecutan-los-ejemplos-de-este-capítulo). Si tu agente corre sin Docker, usa los comandos equivalentes de esa sección.

### Ejemplo 1. Arrancar ChuspaPulse con tu propio `pulso.toml`

**Datos de entrada:** puerto `8081`, intervalo de `5` segundos y umbrales de `70`, `80` y `90` por ciento.

1. Entra en la carpeta de trabajo: `cd ~/cfg-prueba`.
2. Crea el archivo `pulso.toml` con el contenido del paso 2.
3. Arranca el contenedor con el comando de la sección [Antes de empezar](#antes-de-empezar-cómo-se-ejecutan-los-ejemplos-de-este-capítulo).
4. Espera unos segundos y lee el log: `docker logs pulse-config`.
5. Consulta la configuración: `curl -s http://localhost:8081/config`.

**Resultado obtenido:**

```text
[2026-12-10 11:26:08] [INFO] chuspapulse v0.1.0 iniciando
[2026-12-10 11:26:08] [INFO] Puerto: 8081
[2026-12-10 11:26:08] [INFO] Base de datos: chuspapulse.db
[2026-12-10 11:26:08] [INFO] GestorAlertas activo -> Umbrales: CPU=70.000000%, RAM=80.000000%, Disco=90.000000%
[2026-12-10 11:26:08] [INFO] Intervalo de muestreo: 5000 ms
[2026-12-10 11:26:08] [INFO] Servidor HTTP escuchando en 0.0.0.0:8081
```

```text
{"interval_ms":5000,"http_port":8081,"log_level":"info","output_format":"json","version":"0.1.0"}
```

El agente usó los valores del archivo: puerto 8081, muestreo cada 5000 ms (5 segundos) y los tres umbrales. Entre estas líneas aparecen además avisos sobre batería y temperatura, que son normales en un contenedor (ver la captura 2).

### Ejemplo 2. Una variable de entorno que gana al archivo

**Datos de entrada:** el mismo `pulso.toml` del ejemplo 1 (puerto `8081`, intervalo de `5` segundos), pero quieres arrancar un contenedor en el puerto `8090`, con mediciones cada `30` segundos y más detalle en el log.

1. Detén el contenedor del ejemplo 1: `docker rm -f pulse-config`.
2. Arranca uno nuevo con tres variables (`-e`). En Git Bash de Windows:

```bash
MSYS_NO_PATHCONV=1 docker run -d --name pulse-env -p 8090:8090 -e CHUSPAPULSE_SERVIDOR_PUERTO=8090 -e CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=30 -e CHUSPAPULSE_NIVEL_LOG=debug -v "$(pwd -W):/etc/pulso" chuspapulse:latest --config /etc/pulso/pulso.toml
```

   (En Linux, macOS o WSL, cambia `$(pwd -W)` por `$(pwd)` y quita `MSYS_NO_PATHCONV=1`.)

3. Espera unos segundos y lee las líneas clave: `docker logs pulse-env 2>&1 | grep -E "Puerto|Intervalo|escuchando"`.
4. Consulta la configuración: `curl -s http://localhost:8090/config`.
5. Borra el contenedor: `docker rm -f pulse-env`.

**Resultado obtenido:**

```text
[2026-12-10 11:43:36] [INFO] Puerto: 8090
[2026-12-10 11:43:36] [INFO] Intervalo de muestreo: 30000 ms
[2026-12-10 11:43:36] [INFO] Servidor HTTP escuchando en 0.0.0.0:8090
```

```text
{"interval_ms":30000,"http_port":8090,"log_level":"debug","output_format":"json","version":"0.1.0"}
```

Las variables ganaron al archivo en los tres datos (puerto 8090 en vez de 8081, 30 segundos en vez de 5 y nivel `debug` en vez de `info`). El archivo `pulso.toml` no se modificó: al arrancar de nuevo sin variables, vuelven los valores del archivo.

### Ejemplo 3. Comprobar un cambio con SIGHUP y aplicarlo reiniciando

**Datos de entrada:** el contenedor `pulse-config` del ejemplo 1 está corriendo, con intervalo de `5` segundos y umbral de CPU de `70.0`. Quieres pasar el intervalo a `20` segundos y bajar el umbral de CPU a `60.0`.

1. Edita el archivo (el comando `sed` cambia las dos líneas; también puedes hacerlo con un editor de texto):

```bash
sed -i 's/intervalo_segundos = 5/intervalo_segundos = 20/; s/cpu_max = 70.0/cpu_max = 60.0/' pulso.toml
grep -E "intervalo_segundos|cpu_max" pulso.toml
```

2. Envía el aviso y espera dos segundos:

```bash
docker kill --signal=HUP pulse-config
sleep 2
```

3. Lee las líneas del log sobre la recarga y consulta `/config`:

```bash
docker logs --since 1m pulse-config 2>&1 | grep -E "SIGHUP|Configuracion"
curl -s http://localhost:8081/config
```

4. Reinicia el agente para aplicar los cambios y comprueba el arranque:

```bash
docker restart pulse-config
sleep 4
docker logs --since 15s pulse-config 2>&1 | grep -E "Intervalo|Umbrales|escuchando"
curl -s http://localhost:8081/config
```

**Resultado obtenido en los pasos 1 a 3** (captura 3):

```text
intervalo_segundos = 20
cpu_max = 60.0
pulse-config
[2026-12-10 11:33:29] [INFO] SIGHUP recibido: recargando configuracion desde /etc/pulso/pulso.toml
[2026-12-10 11:33:29] [WARN] Configuracion recargada y valida. Campos modificados que requieren reiniciar el agente: sampler.intervalo_segundos, umbrales.cpu_max
{"interval_ms":20000,"http_port":8081,"log_level":"info","output_format":"json","version":"0.1.0"}
```

**Resultado obtenido en el paso 4** (captura 4):

```text
pulse-config
[2026-12-10 11:36:11] [INFO] GestorAlertas activo -> Umbrales: CPU=60.000000%, RAM=80.000000%, Disco=90.000000%
[2026-12-10 11:36:11] [INFO] Intervalo de muestreo: 20000 ms
[2026-12-10 11:36:11] [INFO] Servidor HTTP escuchando en 0.0.0.0:8081
{"interval_ms":20000,"http_port":8081,"log_level":"info","output_format":"json","version":"0.1.0"}
```

El agente no se detuvo con `SIGHUP`: confirmó que el archivo era válido y listó exactamente qué cambió (`sampler.intervalo_segundos` y `umbrales.cpu_max`). Los valores nuevos solo se aplicaron tras `docker restart`: el log de arranque pasó de `5000 ms` y `CPU=70` a `20000 ms` y `CPU=60`. Al terminar, borra el contenedor con `docker rm -f pulse-config`.

## Errores frecuentes y consejos prácticos

| Problema | Causa probable | Cómo resolverlo |
| :--- | :--- | :--- |
| Cambié `pulso.toml`, envié `SIGHUP` y el agente sigue igual | En esta versión, todos los cambios requieren reiniciar el agente | Reinicia el agente (paso 6) |
| El agente arranca en el puerto `8080` y no en el que puse | No encontró tu archivo y usó los valores por defecto: lo ejecutaste desde otra carpeta o el archivo tiene otro nombre | Arranca desde la carpeta del archivo o usa `--config mi-config.toml`. Revisa la línea `Puerto:` del log |
| `Valor inválido para puerto: 70000 (debe estar entre 1 y 65535)` | Puerto fuera de rango | Usa un número entre 1 y 65535 |
| `Error al cargar configuracion: Valor inválido para puerto: debe ser un entero entre 1 y 65535` | Escribiste el puerto entre comillas (`puerto = "8081"`) | Escríbelo sin comillas: `puerto = 8081` |
| `Valor inválido para nivel_log: ruidoso` | Nivel de log que no existe | Usa `debug`, `info`, `warn` o `error` |
| `Valor inválido para cpu_max: 150.000000 (debe estar entre 0.0 y 100.0)` | Un umbral es un porcentaje y no puede pasar de 100 | Usa un valor entre 0 y 100 (igual para `ram_max` y `disco_max`) |
| `Error parseando 'pulso.toml': ...` | El archivo tiene un error de escritura, por ejemplo una clave sin valor (`puerto =`) o un corchete sin cerrar | Revisa la línea que indica el mensaje y corrige la sintaxis |
| El agente arranca, pero ignora un valor que escribí (por ejemplo, el intervalo sigue en 10 segundos o el umbral de CPU en 80) | El valor está entre comillas (`intervalo_segundos = "5"`, `cpu_max = "70"`), es decimal (`intervalo_segundos = 2.5`) o la clave está mal escrita (`intervalo_segundo`). El agente no avisa y usa el valor por defecto | Escribe números sin comillas y el intervalo como entero. Comprueba siempre el log de arranque |
| `Valor inválido para CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS: '30s' (debe ser un entero positivo de segundos)` | La variable lleva texto además del número | Usa solo dígitos: `30` |
| `Error: el archivo de configuracion no existe: no-existe.toml` | La ruta de `--config` es incorrecta | Revisa el nombre y la carpeta, y pasa la ruta completa si hace falta |
| Cambié el archivo, pero un dato no cambia | Hay una variable `CHUSPAPULSE_*` que lo fija y gana al archivo | Quita la variable o cámbiala (paso 4) |
| Tras `SIGHUP`, `/config` muestra valores nuevos pero las mediciones siguen al ritmo anterior | `/config` muestra lo último que leyó del archivo, no lo que el agente está aplicando | Es lo esperado: reinicia el agente para aplicar los cambios |
| `kill -HUP` dice que no encuentra el proceso | El número de proceso es incorrecto o el agente no está corriendo | Usa `pkill -HUP chuspapulse` o consulta el número con `pgrep chuspapulse`. Con Docker, usa `docker kill --signal=HUP pulse-config` |
| Docker responde `failed to connect to the docker API` | Docker Desktop no está en marcha | Abre Docker Desktop, espera a que diga **Engine running** y repite el comando |
| Cambié `pulso.toml` pero el contenedor no ve el cambio | Compartiste solo el archivo y no la carpeta, o el editor reemplazó el archivo | Comparte la carpeta completa con `-v` (ver [Antes de empezar](#antes-de-empezar-cómo-se-ejecutan-los-ejemplos-de-este-capítulo)) |

**Consejos prácticos**

- Después de editar el archivo, envía un `SIGHUP` para comprobar que es válido **antes** de reiniciar.
- Tras cada reinicio, revisa las primeras líneas del log: confirman qué configuración quedó en uso.
- Haz una copia de tu `pulso.toml` antes de cambiarlo (por ejemplo, `cp pulso.toml pulso.toml.bak`).
- Usa variables de entorno para pruebas rápidas y el archivo para la configuración permanente.
- Escribe siempre los números sin comillas y los textos entre comillas.

## Navegación del manual

- Índice del manual: [Manual de Usuario](../README.md)
- Capítulo anterior: [Capítulo 3. Guía completa de opciones CLI](../03-guia-completa-de-opciones-cli/README.md)
- Capítulo siguiente: [Capítulo 5. Guía de métricas y colectores](../05-guia-de-metricas-y-colectores/README.md)
