# Capítulo 12. Solución de problemas y preguntas frecuentes

## Propósito y qué aprenderás en este capítulo

Este capítulo te ayuda a resolver los problemas más comunes al usar ChuspaPulse: un puerto ocupado, un archivo de configuración con errores, la falta de sensores de temperatura o batería, el estado de `/ready` y una base de datos sin permisos de escritura.

**Requisitos previos:** haber compilado ChuspaPulse (el programa queda en `./build/bin/chuspapulse`) y saber abrir una terminal. Los comandos de este capítulo se probaron en Linux (Ubuntu).

## Explicación paso a paso

### 1. El puerto 8080 está ocupado

**Qué ocurre:** ChuspaPulse en modo continuo (sin `--once`) ofrece una API web en el puerto `8080`. Si otro programa ya usa ese puerto, **ChuspaPulse no muestra ningún error**: sigue funcionando y escribe en el registro `Servidor HTTP escuchando en 0.0.0.0:8080`, pero las consultas web no llegan a él.

**Cómo detectarlo:**

1. Pregunta a ChuspaPulse si responde:

   ```bash
   curl -i http://localhost:8080/health
   ```

   Si funciona, verás `HTTP/1.1 200 OK` y un texto con `"status":"ok"`. Si ves otra respuesta (por ejemplo, una página distinta o un error 404), otro programa está usando el puerto.

2. Averigua qué programa lo usa:

   ```bash
   ss -ltnp | grep 8080
   ```

**Cómo resolverlo:** cierra el otro programa, o cambia el puerto de ChuspaPulse en un archivo de configuración:

```toml
[http]
puerto = 8081
```

y ejecútalo con `./build/bin/chuspapulse --config ruta/al/archivo.toml`.

### 2. El archivo de configuración tiene un error de sintaxis

**Qué ocurre:** si el archivo `.toml` está mal escrito, ChuspaPulse no arranca y muestra el motivo.

1. Ejecuta con tu archivo:

   ```bash
   ./build/bin/chuspapulse --once --config /tmp/malo.toml
   ```

2. Si hay un error, verás una línea que empieza con `[chuspapulse] Error al cargar configuracion:`, el nombre del archivo y la causa. Por ejemplo, un encabezado `[http` sin el corchete de cierre `]`.
3. Abre el archivo, corrige la línea y vuelve a ejecutar. Si todo está bien, el programa arranca normalmente.

### 3. No aparecen la batería ni la temperatura

**Qué ocurre:** en máquinas virtuales, contenedores o WSL es normal que el equipo no tenga sensores. ChuspaPulse **no falla**: avisa y omite esas métricas. Verás líneas como:

```text
[bateria_collector] Fuente de bateria no disponible en '/sys/class/power_supply/BAT0'.
[WARN] temp_collector: No se pudo abrir el archivo de temperatura [/sys/class/thermal/thermal_zone0/temp]
```

**Qué comprobar:**

```bash
ls /sys/class/thermal /sys/class/power_supply
```

- ChuspaPulse busca la batería en `BAT0` y la temperatura en `thermal_zone0`. Si tu equipo usa otros nombres (por ejemplo `BAT1`), esas métricas no aparecerán aunque el hardware exista.
- En ese caso, el resto de las métricas (CPU, memoria, disco, red) funciona con normalidad.

### 4. `/ready` responde 503

**Qué significa:** `/ready` indica si ChuspaPulse está listo para trabajar. Comprueba dos componentes: el almacenamiento (`storage`) y el muestreador (`sampler`).

```bash
curl -i http://localhost:8080/ready
```

- **200 OK** con `"status":"ready"`: todo está bien. Ejemplo real: `{"status":"ready","componentes":{"storage":true,"sampler":true}}`.
- **503** con `"status":"not_ready"`: algún componente figura como `false`. Revisa el registro del programa para ver cuál falló (por ejemplo, la base de datos del punto siguiente).

### 5. La base de datos no se puede escribir

**Qué ocurre:** ChuspaPulse guarda las muestras en un archivo SQLite (por defecto `chuspapulse.db`, en la carpeta donde lo ejecutas). Si la carpeta no permite escribir, el programa se detiene al arrancar con:

```text
terminate called after throwing an instance of 'SQLite::Exception'
  what():  unable to open database file
Aborted
```

**Cómo resolverlo:**

1. Mira la ruta en el registro: `Base de datos: /tmp/solo-lectura/x.db`.
2. Elige una carpeta donde tengas permiso de escritura, o corrige los permisos de la carpeta.
3. Si cambias la ruta, indícala en tu configuración:

   ```toml
   [storage]
   ruta_db = "chuspapulse.db"
   ```

## Ejemplos completos

### Ejemplo 1: configuración con error y su corrección

**Datos de entrada:** un archivo `/tmp/malo.toml` con este contenido (falta el corchete de cierre):

```toml
[http
puerto = 8080
```

**Pasos:**

1. Ejecutar `./build/bin/chuspapulse --once --config /tmp/malo.toml`.
2. Leer el mensaje de error (ver la captura 1).
3. Corregir el archivo para que diga `[http]` y ejecutar de nuevo con ese archivo (ver la captura 2).

**Resultado:** primero, el aviso `Error al cargar configuracion`. Después de corregirlo, el programa arranca y entrega las métricas.

![Terminal mostrando el error al cargar un archivo de configuración con sintaxis inválida](./captura-01-error-toml.png)

*Captura 1.* Se ve el comando ejecutado y debajo la línea `[chuspapulse] Error al cargar configuracion: ...`, que indica el archivo y la causa (se esperaba un `]`). No hay métricas: el programa se detuvo antes de empezar.

![Terminal mostrando ChuspaPulse arrancando correctamente con la configuración corregida](./captura-02-config-corregida.png)

*Captura 2.* Se ve el archivo ya corregido y la ejecución con él. Aparecen los mensajes `[INFO]` de inicio y la salida con las métricas, que empieza con `{"metricas":[`. Ya no hay ningún error de configuración.

### Ejemplo 2: base de datos en una carpeta sin permisos

**Datos de entrada:** una carpeta de solo lectura y un archivo de configuración que apunta a ella.

```bash
mkdir -p /tmp/solo-lectura && chmod 555 /tmp/solo-lectura
printf '[storage]\nruta_db = "/tmp/solo-lectura/x.db"\n' > /tmp/sinperm.toml
```

**Pasos:**

1. Ejecutar `./build/bin/chuspapulse --config /tmp/sinperm.toml` con tu usuario normal (no como administrador).
2. Observar que el registro muestra `Base de datos: /tmp/solo-lectura/x.db` y enseguida `unable to open database file` y `Aborted`.
3. Cambiar `ruta_db` a una carpeta escribible, por ejemplo `"chuspapulse.db"`, y volver a ejecutar.

**Resultado:** con la ruta corregida, el programa arranca y el registro muestra `Servidor HTTP escuchando`.

## Errores frecuentes y consejos prácticos

| Problema | Causa | Cómo resolverlo |
| :--- | :--- | :--- |
| `cpu.usage` siempre vale `0.0` con `--once` | Con una sola lectura no hay una medición anterior para comparar | Es normal en `--once`. Usa el modo continuo: desde la segunda muestra el valor es real |
| No hay métricas de batería ni temperatura | El equipo no tiene esos sensores, o usan otro nombre (`BAT1`) | Es un aviso, no un fallo. Revisa `ls /sys/class/power_supply` |
| `Error al cargar configuracion` | Error de sintaxis en el `.toml` | Corrige la línea indicada en el mensaje |
| El puerto 8080 no responde como ChuspaPulse | Otro programa usa el puerto | `ss -ltnp \| grep 8080` y cierra ese programa o cambia `puerto` |
| `unable to open database file` y `Aborted` | La carpeta de la base de datos no permite escribir | Cambia `ruta_db` a una carpeta escribible |
| `/ready` devuelve 503 | `storage` o `sampler` no están listos | Revisa el registro y corrige la causa |

**Consejos:**

- Lee siempre el registro en pantalla: las líneas `[WARN]` y `Error` dicen qué ocurre.
- Para ver todas las opciones: `./build/bin/chuspapulse --help`.
- Ejecuta el programa con tu usuario normal, no con `sudo`.

## Navegación del manual

- [Índice del manual](../README.md)
- Capítulo anterior: [11. Ejecución como servicio en producción](../11-ejecucion-como-servicio-en-produccion/README.md)
- Capítulo siguiente: [13. Glosario para usuarios](../13-glosario-para-usuarios/README.md)