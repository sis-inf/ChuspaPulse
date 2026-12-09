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
- Una terminal en Linux, en WSL o dentro de Docker. La recarga con `SIGHUP` no existe en Windows nativo.
- Un editor de texto y `curl` instalado.

> **Nota:** los valores de los ejemplos (puertos, horas, números de proceso) son de una prueba concreta. En tu equipo serán distintos.

## Explicación detallada paso a paso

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

`SIGHUP` es un aviso que se le envía al programa mientras corre. Con ChuspaPulse sirve para que **vuelva a leer el archivo de configuración y compruebe que es válido**, sin detenerse. El comando `kill -HUP` **no** cierra el programa: solo envía el aviso.

**Cómo enviarlo**

```bash
pkill -HUP chuspapulse
```

Si prefieres indicar el número de proceso, primero búscalo y luego úsalo:

```bash
pgrep chuspapulse
kill -HUP 12345
```

Reemplaza `12345` por el número que mostró `pgrep`. Si el agente corre en Docker:

```bash
docker kill --signal=HUP pulse-config
```

`pulse-config` es el nombre del contenedor del ejemplo; consulta el tuyo con `docker ps`. En Docker, este comando solo envía el aviso y no detiene el contenedor.

**Qué responde el agente.** Escribe en el log una de estas tres respuestas:

| Situación | Línea que aparece en el log |
| :--- | :--- |
| El archivo es válido y no cambió nada | `[INFO] Configuracion recargada y valida: sin cambios.` |
| El archivo es válido y cambiaron datos | `[WARN] Configuracion recargada y valida. Campos modificados que requieren reiniciar el agente: ...` (con la lista de campos) |
| El archivo tiene un error | `[ERROR] No se pudo recargar la configuracion: ... Se conserva la configuracion activa.` |

En todos los casos aparece antes la línea `[INFO] SIGHUP recibido: recargando configuracion desde pulso.toml`.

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

- Después de un `SIGHUP` válido, la ruta `/config` ya muestra los valores nuevos, **aunque el agente todavía no los esté usando**. Para saber qué está aplicando de verdad, fíjate en el log: el ritmo de las mediciones no cambia hasta reiniciar.
- Las variables de entorno del proceso siguen mandando: si un dato está fijado por una variable `CHUSPAPULSE_*`, cambiarlo en el archivo no tiene efecto, ni al recargar ni al reiniciar (salvo que cambies o quites la variable).

![Terminal con el envío de SIGHUP a ChuspaPulse, el log con la lista de campos modificados y la respuesta de /config con los valores nuevos](./captura-03-log-sighup.png)

**Qué ves en la captura 3:**

- Primero se edita el archivo (no se muestra) y se ejecuta `docker kill --signal=HUP pulse-config`. Docker responde escribiendo el nombre del contenedor, `pulse-config`. Luego `sleep 2` espera dos segundos y `docker logs --tail 6 pulse-config` muestra las últimas líneas del log.
- La línea `[INFO] SIGHUP recibido: recargando configuracion desde /etc/pulso/pulso.toml` confirma que el agente recibió el aviso y qué archivo leyó dentro del contenedor.
- La línea `[WARN] Configuracion recargada y valida. Campos modificados que requieren reiniciar el agente: sampler.intervalo_segundos, umbrales.cpu_max, nivel_log` indica que el archivo es correcto y que se cambiaron tres datos: el intervalo, el umbral de CPU y el nivel de log.
- Las líneas `[WARN] temp_collector` siguen apareciendo cada 5 segundos (03:23:52, 03:23:57): el muestreo **no cambió** aunque el archivo ahora diga 20 segundos.
- Al final, `curl -s http://localhost:8081/config` devuelve `"interval_ms":20000` y `"log_level":"warn"`, los valores nuevos leídos del archivo (ver el segundo detalle de arriba).

### Paso 6. Aplicar los cambios: reiniciar el agente

Para que los cambios se apliquen, detén el agente y vuelve a arrancarlo:

- Si lo ejecutas en una terminal: pulsa `Ctrl+C` y arráncalo de nuevo.
- Si usas Docker: `docker restart pulse-config`.

Después, comprueba el log de arranque y `/config` como en el paso 4.

## Ejemplos completos de principio a fin

### Ejemplo 1. Arrancar ChuspaPulse con tu propio `pulso.toml`

**Datos de entrada:** puerto `8081`, intervalo de `5` segundos y umbrales de `70`, `80` y `90` por ciento.

1. Crea una carpeta de prueba y entra en ella: `mkdir cfg-prueba && cd cfg-prueba`.
2. Crea el archivo `pulso.toml` con el contenido del ejemplo del paso 2.
3. Arranca el agente desde esa carpeta (ajusta la ruta del programa a la de tu equipo): `/ruta/a/build/bin/chuspapulse`.
4. Lee las primeras líneas del log.
5. En otra terminal, ejecuta `curl -s http://localhost:8081/config`.

**Resultado obtenido:**

```text
[2026-12-09 20:38:12] [INFO] chuspapulse v0.1.0 iniciando
[2026-12-09 20:38:12] [INFO] Puerto: 8081
[2026-12-09 20:38:12] [INFO] Base de datos: chuspapulse.db
[2026-12-09 20:38:12] [INFO] GestorAlertas activo -> Umbrales: CPU=70.000000%, RAM=80.000000%, Disco=90.000000%
[2026-12-09 20:38:12] [INFO] Intervalo de muestreo: 5000 ms
[2026-12-09 20:38:12] [INFO] Servidor HTTP escuchando en 0.0.0.0:8081
```

```text
{"interval_ms":5000,"http_port":8081,"log_level":"info","output_format":"json","version":"0.1.0"}
```

El agente usó los valores del archivo: puerto 8081, muestreo cada 5000 ms (5 segundos) y los tres umbrales. En el log pueden aparecer además avisos sobre batería y temperatura si tu equipo no tiene esos sensores.

### Ejemplo 2. Una variable de entorno que gana al archivo

**Datos de entrada:** el mismo `pulso.toml` del ejemplo 1 (puerto `8081`, intervalo de `5` segundos), pero quieres arrancar una vez en el puerto `8090`, con mediciones cada `30` segundos y más detalle en el log.

1. Detén el agente del ejemplo 1 con `Ctrl+C`.
2. Arráncalo con tres variables delante del comando:
   `CHUSPAPULSE_SERVIDOR_PUERTO=8090 CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=30 CHUSPAPULSE_NIVEL_LOG=debug /ruta/a/build/bin/chuspapulse`
3. Lee las líneas `Puerto`, `Intervalo de muestreo` y `Servidor HTTP escuchando`.
4. En otra terminal, ejecuta `curl -s http://localhost:8090/config`.

**Resultado obtenido:**

```text
[2026-12-09 20:38:28] [INFO] Puerto: 8090
[2026-12-09 20:38:28] [INFO] Intervalo de muestreo: 30000 ms
[2026-12-09 20:38:28] [INFO] Servidor HTTP escuchando en 0.0.0.0:8090
```

```text
{"interval_ms":30000,"http_port":8090,"log_level":"debug","output_format":"json","version":"0.1.0"}
```

Las variables ganaron al archivo en los tres datos (puerto 8090 en vez de 8081, 30 segundos en vez de 5 y nivel `debug` en vez de `info`). El archivo `pulso.toml` no se modificó: al arrancar de nuevo sin variables, vuelven los valores del archivo.

### Ejemplo 3. Comprobar un cambio con SIGHUP antes de reiniciar

**Datos de entrada:** el agente del ejemplo 1 está corriendo. Quieres pasar el intervalo a `20` segundos, bajar el umbral de CPU a `60` y poner el nivel de log en `warn`.

1. Edita `pulso.toml`: `intervalo_segundos = 20`, `cpu_max = 60.0` y `nivel_log = "warn"`.
2. Envía el aviso: `pkill -HUP chuspapulse`.
3. Lee las últimas líneas del log del agente.
4. Para probar un error, cambia `cpu_max = 60.0` por `cpu_max = 150.0` y envía el aviso otra vez.
5. Corrige el valor a `60.0`, envía el aviso otra vez y reinicia el agente para aplicar los cambios.

**Resultado obtenido en el paso 3** (archivo válido, con cambios):

```text
[2026-12-09 20:38:16] [INFO] SIGHUP recibido: recargando configuracion desde pulso.toml
[2026-12-09 20:38:16] [WARN] Configuracion recargada y valida. Campos modificados que requieren reiniciar el agente: sampler.intervalo_segundos, umbrales.cpu_max, nivel_log
```

**Resultado obtenido en el paso 4** (valor fuera de rango):

```text
[2026-12-09 20:38:17] [INFO] SIGHUP recibido: recargando configuracion desde pulso.toml
[2026-12-09 20:38:17] [ERROR] No se pudo recargar la configuracion: Valor inválido para cpu_max: 150.000000 (debe estar entre 0.0 y 100.0). Se conserva la configuracion activa.
```

El agente no se detuvo en ninguno de los dos casos. La primera respuesta confirma que el archivo es correcto y lista exactamente qué cambió; la segunda avisa del error y conserva la configuración anterior, de modo que puedes corregir el archivo antes de reiniciar.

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
| `kill -HUP` dice que no encuentra el proceso | El número de proceso es incorrecto o el agente no está corriendo | Usa `pkill -HUP chuspapulse` o consulta el número con `pgrep chuspapulse` |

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
