# Ergonomía de salida CLI y logs

## Objetivo y alcance

Este documento evalúa la experiencia de usuario de la interfaz de línea de comandos
de ChuspaPulse: ayuda, salida estándar, formato de texto, mensajes de error, códigos
de salida y accesibilidad en terminal. El análisis se hizo sobre la rama `dev` y no
modifica código fuente.

Archivos revisados:

| Archivo | Elementos revisados |
|---|---|
| `src/cli/arg_parser.cpp` | `print_help()`, `parse_metrics()`, `analizar_argumentos()` |
| `src/formatters/formatter_text.cpp` | `FormatterText::formatear()` y `formatearHistorial()` |
| `src/utils/console_formatter.cpp` | `formatAsTable()`, `printMetrics()`, `aGB()`, `aKB()`, `barraProgreso()` |
| `src/utils/formato_bytes.cpp` | `formatearBytesHumanos()` |
| `src/config/config.cpp` | variables de entorno, validación y `recargar()` |
| `src/main.cpp` | modo `--once`, carga de configuración y recarga por `SIGHUP` |
| `README.md`, `docs/formatters.md`, `docs/configuracion_agente.md` | documentación de referencia |

## Resumen ejecutivo

La CLI tiene una base sólida: valida argumentos, usa códigos de salida consistentes
para ayuda y errores, separa datos (`stdout`) de logs (`stderr`) en modo `--once` y
no depende de colores ANSI. Sin embargo, todavía hay inconsistencias que afectan la
comprensión y la automatización:

1. `--help` no documenta `--config`, los valores por defecto ni los códigos de salida.
2. `--metrics` parece limitar todas las métricas, pero solo controla CPU, RAM y disco;
   red, procesos, carga, uptime y temperatura siguen activos.
3. El formato `text` y la tabla de `console_formatter.cpp` no comparten criterios de
   unidades ni nombres de métricas.
4. Hay nombres de métricas de RAM que no coinciden entre formateadores y colectores,
   lo que puede mostrar la RAM en cero.
5. Los errores de configuración no aprovechan la información de línea/columna de TOML.
6. `NO_COLOR` no se lee explícitamente, aunque hoy no se emite color; la tabla usa
   caracteres Unicode que pueden fallar en terminales no UTF-8.

## 1. Ayuda (`--help`)

La ayuda actual se construye en `print_help()` de `src/cli/arg_parser.cpp`:

```text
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

### Hallazgos

- **Falta `--config <ruta>`.** El argumento está implementado y validado en
  `analizar_argumentos()`, pero no aparece en la ayuda. Tampoco se explica que el
  archivo por defecto es `chuspapulse.toml` y que, si no existe, se usa
  `pulso.toml` como nombre histórico (`CONFIG_POR_DEFECTO` y `CONFIG_HISTORICO`
  en `src/cli/arg_parser.h`).
- **`--metrics` es ambiguo.** `crearRegistroColectores()` en
  `src/collectors/collector_registry.cpp` siempre agrega batería, red, procesos,
  carga promedio, uptime y temperatura. `--metrics` solo habilita o deshabilita
  CPU, RAM y disco. La ayuda sugiere que la lista controla todas las métricas.
- **No hay ejemplos ni códigos de salida.** Un usuario nuevo no sabe cuál es el
  comando mínimo para una lectura, cómo cambiar el formato ni qué significan los
  códigos `0` y `1`.
- **No se documentan las variables de entorno.** `src/config/config.cpp` acepta
  `CHUSPAPULSE_SERVIDOR_HOST`, `CHUSPAPULSE_SERVIDOR_PUERTO`,
  `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS`, `CHUSPAPULSE_STORAGE_RUTA_DB`,
  `CHUSPAPULSE_NIVEL_LOG` y `CHUSPAPULSE_OUTPUT_FORMAT`, pero `--help` no las menciona.
- **No se aclara el alcance de `--format`.** El texto dice “con `--once`”, lo cual
  es correcto, pero sería útil indicar explícitamente que en modo daemon el formato
  de salida no aplica.
- **La ayuda sí termina con código 0.** `main()` distingue
  `ResultadoParseo::AyudaMostrada` y retorna `0`; esto es correcto y debe conservarse.

### Propuesta antes/después

Antes:

```text
$ chuspapulse --help
Uso:
  chuspapulse [opciones]
...
```

Después:

```text
ChuspaPulse 0.1.0 — agente ligero de monitoreo

Uso:
  chuspapulse [opciones]
  chuspapulse --once [--format json|csv|prometheus|text]
  chuspapulse --config /etc/chuspapulse/pulso.toml

Opciones:
  --config <ruta>    Archivo TOML (por defecto: chuspapulse.toml;
                     si no existe, se usa pulso.toml)
  --interval <ms>    Intervalo de muestreo (101 a 3600000 ms)
  --metrics <lista>  Colectores CPU/RAM/disco: cpu,ram,disk
                     (red, procesos y otros colectores siguen activos)
  --once             Ejecuta una lectura y sale
  --format <fmt>     Formato de --once: json, csv, prometheus o text
  -h, --help         Muestra esta ayuda y sale con código 0
  --version          Muestra la versión y sale con código 0

Variables de entorno:
  CHUSPAPULSE_SERVIDOR_HOST, CHUSPAPULSE_SERVIDOR_PUERTO,
  CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS, CHUSPAPULSE_STORAGE_RUTA_DB,
  CHUSPAPULSE_NIVEL_LOG, CHUSPAPULSE_OUTPUT_FORMAT

Ejemplos:
  chuspapulse --once
  chuspapulse --once --format text
  chuspapulse --interval 5000

Códigos de salida:
  0  Éxito, ayuda o versión
  1  Error de argumentos o de configuración
```

## 2. Salida estándar y formato de texto

### Comportamiento actual

`FormatterText::formatear()` en `src/formatters/formatter_text.cpp` genera cuatro
líneas con timestamp ISO 8601 en UTC y valores legibles:

```text
2026-12-01T12:00:00Z
  CPU       : 12.5%
  RAM       : 3.2 GB/0.0 B
  Disco     : 120.0 GB/500.0 GB
  Red       : 1.2 MB/800.0 KB
```

Usa `formatearBytesHumanos()` de `src/utils/formato_bytes.cpp`, que escala entre
`B`, `KB`, `MB`, `GB` y `TB` con factor 1024 y un decimal.

`src/utils/console_formatter.cpp` tiene una tabla ASCII alternativa con barras de
progreso. Sin embargo, la tabla usa `aGB()` y `aKB()` con valores fijos: RAM y disco
siempre en GB, red siempre en KB/s. Además, `formatAsTable()` no se invoca desde
`main.cpp`; solo se conserva como utilidad y `printMetrics()` está marcada como
`@deprecated`.

### Hallazgos

- **RAM total en cero con los colectores actuales.** `FormatterText` busca
  `memory.total`, pero `CollectorMemory::recolectar()` en
  `src/collectors/memory/ram_usage.cpp` solo emite `memory.used`. El total queda en
  `0.0` y la salida muestra `RAM: <usado>/0.0 B`. Hay que emitir el total o calcularlo
  en el formateador.
- **Nombres de métricas de RAM inconsistentes en la tabla.** `formatAsTable()` acepta
  `ram.used`/`ram.usado` y `ram.total`, mientras el registro actual emite
  `memory.used` y no emite el total. Si se conectara la tabla, la RAM aparecería en
  cero. La red sí es compatible: la tabla acepta `network.rx`/`network.tx` y también
  `net.rx`/`net.tx`, que es lo que emite el colector. `FormatterText` usa
  `memory.used` y `net.rx`/`net.tx`.
- **Unidades binarias con nombres decimales.** `formatearBytesHumanos()` divide entre
  1024 pero etiqueta `KB`, `MB`, `GB` y `TB`. Lo mismo ocurre con `aGB()` y `aKB()`.
  Para evitar ambigüedad se debe usar `KiB`, `MiB`, `GiB`, `TiB`, o documentar
  explícitamente que se usan múltiplos de 1024.
- **La red no indica si es total o tasa.** `FormatterText` imprime `net.rx` y
  `net.tx` como valores legibles, pero no agrega `/s`. El comentario del código habla
  de “bytes-por-segundo”, aunque `NetworkCollector` devuelve el acumulado de
  `/proc/net/dev`. La etiqueta debe decir “RX/TX acumulado” o calcular una tasa real.
  La tabla de `console_formatter.cpp` agrega `/s`, pero usa el mismo acumulado: es
  potencialmente engañoso.
- **Dos estilos visuales para la misma información.** El formato `text` es lineal y
  la tabla ASCII no se usa. Mantener ambos sin una decisión explícita duplica lógica y
  confunde qué salida esperar de `--format text`.
- **Ancho y Unicode.** La tabla usa `Métrica` y `↓↑`; en terminales no UTF-8 o con
  `LC_ALL=C` pueden verse caracteres corruptos. El formato lineal usa etiquetas ASCII,
  lo cual es más portable.

### Propuesta antes/después

Antes:

```text
2026-12-01T12:00:00Z
  CPU       : 12.5%
  RAM       : 3.2 GB/0.0 B
  Disco     : 120.0 GB/500.0 GB
  Red       : 1.2 MB/800.0 KB
```

Después, con unidades IEC, porcentajes y semántica explícita:

```text
2026-12-01T12:00:00Z
  CPU       : 12.5 %
  RAM       : 3.2 GiB / 8.0 GiB (40.0 %)
  Disco     : 120.0 GiB / 500.0 GiB (24.0 %)
  Red       : RX 1.2 MiB (acumulado) / TX 800.0 KiB (acumulado)
```

Si se decide calcular tasas reales, la etiqueta debe ser `RX 1.2 MiB/s` y
`TX 800.0 KiB/s`, no agregar `/s` a un acumulado.

## 3. Errores, logs y códigos de salida

### Comportamiento actual

- Los errores de argumentos se escriben en `std::cerr` desde
  `src/cli/arg_parser.cpp` con el prefijo `Error:`.
- Los errores de configuración se capturan en `main()` y se imprimen como
  `[chuspapulse] Error al cargar configuracion: ...`, con retorno `1`.
- El logger de `src/utils/logging/logger.cpp` escribe en `stderr` con timestamp y
  nivel (`[2026-12-01 12:00:00] [INFO] ...`).
- `--help` retorna `0`; `--version` retorna `0`; argumentos inválidos y errores de
  configuración retornan `1`.

### Hallazgos

- **Un solo código para todos los errores.** Hoy no se distingue un error de uso
  (`--interval abc`) de un TOML inválido o de un fallo de almacenamiento. Para scripts
  puede ser útil una tabla estable de códigos.
- **Errores TOML sin línea/columna explícita.** `src/config/config.cpp` captura
  `toml::parse_error` y usa `e.description()`, pero no usa `e.source()` para incluir
  archivo, línea y columna. El mensaje puede ser difícil de ubicar en archivos grandes.
- **Archivo por defecto ausente silencioso.** `cargar()` usa valores por defecto si el
  archivo no existe. Para una instalación recién creada es cómodo, pero un aviso en
  `stderr` evitaría pensar que se leyó una configuración inexistente. Un `--config`
  explícito sí falla si el archivo no existe, lo cual es correcto.
- **Formato de error poco uniforme.** `Error:` en la CLI y
  `[chuspapulse] Error al cargar configuracion:` en `main()` son dos estilos. Conviene
  un prefijo común, por ejemplo `chuspapulse: error:`.
- **Los logs van a `stderr` y los datos a `stdout`.** Esto es correcto para
  `chuspapulse --once --format json | jq` y debe mantenerse.

### Propuesta de códigos

| Código | Significado |
|---:|---|
| `0` | Éxito, `--help` o `--version` |
| `1` | Error de uso de CLI (argumento inválido, falta valor, formato no soportado) |
| `2` | Error de configuración (TOML inválido, variable de entorno inválida) |
| `3` | Error de almacenamiento o de arranque del servicio |
| `4` | Error de recolección no recuperable |

Si se prefiere no romper scripts existentes, se puede mantener `1` para todo y
documentarlo; en ese caso la tabla anterior queda como propuesta futura.

### Propuesta antes/después

Antes:

```text
Error: --interval fuera de rango: 99999999 ms (permitido: 101 a 3600000 ms)
```

Después:

```text
chuspapulse: error: valor inválido para --interval: '99999999'
  causa: debe estar entre 101 y 3600000 ms
  ayuda: usa --interval 1000 para muestrear cada segundo
```

## 4. Accesibilidad en terminal y `NO_COLOR`

- **No se emite color ANSI.** No hay secuencias de escape en `src/`; por tanto,
  `NO_COLOR` no se consulta porque no hay color que desactivar. La salida es
  accesible por defecto y funciona bien en pipes y archivos.
- **Si se agrega color en el futuro**, debe respetarse el estándar
  [`NO_COLOR`](https://no-color.org/): si la variable existe y no está vacía, no
  emitir color. También conviene desactivarlo cuando `stdout` no es un TTY
  (`isatty(STDOUT_FILENO) == 0`) o cuando `TERM=dumb`.
- **Unicode en la tabla.** `formatAsTable()` usa `Métrica` y `↓↑`. Para terminales
  con codificación no UTF-8 se propone un modo ASCII (`Metrica`, `RX/TX`) o detectar
  `LC_ALL`/`LANG` y degradar.
- **Barras de progreso.** Usan `#` y `-`, lo cual es correcto y no depende de color.
- **Logs y datos separados.** Mantener los logs en `stderr` permite usar
  `--once --format json > datos.json` sin contaminar el JSON.

## 5. Propuestas priorizadas

| Prioridad | Propuesta | Archivos principales | Beneficio |
|---|---|---|---|
| Alta | Documentar `--config`, archivo por defecto y variables de entorno en `--help` | `src/cli/arg_parser.cpp` | Descubrimiento y menos soporte |
| Alta | Alinear los nombres de RAM (`memory.used`/`ram.used`) y emitir `memory.total` | `src/formatters/formatter_text.cpp`, `src/utils/console_formatter.cpp`, `src/collectors/memory/ram_usage.cpp` | Evita que la RAM aparezca en cero |
| Alta | Aclarar el alcance real de `--metrics` | `src/cli/arg_parser.cpp`, `README.md` | Evita expectativas incorrectas |
| Media | Unificar unidades (IEC) y semántica de red (total vs tasa) | `src/utils/formato_bytes.cpp`, `src/formatters/formatter_text.cpp`, `src/utils/console_formatter.cpp` | Lectura correcta |
| Media | Incluir línea/columna en errores TOML y unificar prefijo de error | `src/config/config.cpp`, `src/cli/arg_parser.cpp`, `src/main.cpp` | Diagnóstico más rápido |
| Media | Documentar códigos de salida y evaluar códigos granulares | `src/main.cpp`, `src/cli/arg_parser.cpp` | Automatización |
| Baja | Modo ASCII y soporte explícito de `NO_COLOR` si se agrega color | `src/utils/console_formatter.cpp` | Accesibilidad |

## 6. Verificación sugerida

Para validar las propuestas cuando se implementen:

```bash
./build/bin/chuspapulse --help
./build/bin/chuspapulse --version
./build/bin/chuspapulse --once --format text
./build/bin/chuspapulse --once --format json | jq .
./build/bin/chuspapulse --interval abc
./build/bin/chuspapulse --config /ruta/inexistente.toml
NO_COLOR=1 ./build/bin/chuspapulse --once --format text
LC_ALL=C ./build/bin/chuspapulse --once --format text
```

Comprobar que:

- `--help` y `--version` salen con `0`.
- Los errores de uso salen con un código distinto de `0` y un mensaje accionable.
- `stdout` contiene solo datos y `stderr` contiene logs/errores.
- `NO_COLOR=1` no cambia la salida si no hay color, y la desactiva si se agrega.
- La salida sigue siendo legible con `LC_ALL=C`.
