# Casos de Uso Avanzados

> **Funciones previstas; no implementadas.** Los escenarios de este documento usan funciones y claves de configuracion que no existen en la version actual de chuspapulse (webhooks de alertas, retencion y downsampling, exportacion Influx y modo `--watch`). Los ejemplos no funcionan todavia. Estado: [roadmap](roadmap.md#funciones-previstas-no-implementadas).

Escenarios completos end-to-end previstos para uso de chuspapulse en entornos de produccion.

## Escenario 1 (previsto): Alertar al equipo por Slack cuando el disco supera el 90%

Combinaria: monitoreo de disco + webhook de alertas.

Hoy las alertas se configuran solo con umbrales (`cpu_max`, `ram_max` y `disco_max` en la seccion `[alertas]` de `pulso.toml`); no existen webhooks ni reglas personalizadas.

Ejemplo del diseno previsto (aun no funciona), en chuspapulse.toml:

    [collectors]
    disk = true

    [alertas]
    habilitadas = true

    [[alertas.reglas]]
    metrica = "disk.used_percent"
    umbral = 90.0
    operador = ">"
    webhook = "https://hooks.slack.com/services/TU/WEBHOOK/URL"
    mensaje = "Disco supero el 90% en {hostname}"

Ejecucion prevista:

    ./chuspapulse --config chuspapulse.toml

Cuando el disco supere el 90%, chuspapulse enviaria automaticamente un mensaje al canal de Slack configurado.

## Escenario 2 (previsto): Mantener 90 dias de historial sin que la base de datos crezca sin control

Combinaria: retencion de datos + downsampling.

Ejemplo del diseno previsto (aun no funciona), en chuspapulse.toml:

    [storage]
    habilitado = true
    ruta = "/var/lib/chuspapulse/datos.db"
    retencion_dias = 90
    downsampling = true
    downsampling_intervalo = "1h"

Con esta configuracion:
- Los datos de los ultimos 90 dias se conservarian completos
- Los datos mas antiguos se comprimirian a una muestra por hora
- La base de datos no creceria indefinidamente

Verificar el tamano de la base de datos es independiente de chuspapulse:

    du -sh /var/lib/chuspapulse/datos.db

## Escenario 3 (previsto): Exportar metricas a un pipeline de Telegraf usando Influx Line Protocol

Combinaria: formato de exportacion InfluxDB + integracion con Telegraf.

Ejemplo del diseno previsto (aun no funciona), en chuspapulse.toml:

    [output]
    formato = "influx"
    destino = "http://localhost:8186/write"

Configuracion de Telegraf (telegraf.conf) para ese diseno:

    [[inputs.http]]
    urls = ["http://localhost:8186/write"]
    data_format = "influx"

    [[outputs.influxdb_v2]]
    urls = ["http://localhost:8086"]
    token = "TU_TOKEN"
    organization = "mi-org"
    bucket = "chuspapulse"

Ejecucion prevista de chuspapulse y Telegraf:

    ./chuspapulse --config chuspapulse.toml &
    telegraf --config telegraf.conf

Las metricas de chuspapulse llegarian automaticamente a InfluxDB via Telegraf.

## Escenario 4 (previsto): Monitorear una maquina de desarrollo sin exponer el agente a la red

Combinaria: modo watch local + sin servidor HTTP.

La opcion `--watch` y la clave `habilitado` del servidor no existen en la version actual. Hoy se pueden usar `--once` y `--format` (consulta `--help`).

Ejemplo del diseno previsto (aun no funciona), en chuspapulse.toml:

    [servidor]
    habilitado = false

    [output]
    formato = "texto"
    destino = "stdout"

Ejecucion prevista en modo watch local:

    ./chuspapulse --watch --config chuspapulse.toml

Con esta configuracion:
- chuspapulse mostraria las metricas en la terminal en tiempo real
- No abriria ningun puerto de red
- No expondria el agente a conexiones externas
- Seria util para depuracion en maquinas de desarrollo