# Guía de Logging Estructurado en JSON

> ⚠️ **Función prevista; no implementada.** La clave `log_formato` no se lee en la versión actual de ChuspaPulse: el agente no emite logs en JSON. Este documento describe el diseño previsto y los ejemplos de configuración no funcionan todavía. Estado: [roadmap](roadmap.md#funciones-previstas-no-implementadas).

## Descripción

ChuspaPulse soportaría un modo de logging estructurado en JSON como alternativa al texto plano. Este modo facilitaría la integración con agregadores de logs externos como **Loki** o **Filebeat**, ya que cada línea de log sería un objeto JSON parseable.

---

## Configuración en ChuspaPulse.toml (prevista)

Para activar el logging estructurado, se agregaría la opción `log_formato` en el archivo `ChuspaPulse.toml`.

Ejemplo del diseño previsto (aún no funciona):

```text
[storage]
ruta_db = "ChuspaPulse.db"
nivel_log = "info"
log_formato = "json"
```

Los valores previstos para `log_formato` serían:

| Valor | Descripción |
|-------|-------------|
| `"text"` | Texto plano legible (valor por defecto) |
| `"json"` | JSON estructurado, una línea por evento |

---

## Esquema del objeto JSON (previsto)

Cada línea de log en modo JSON tendría el siguiente esquema:

```json
{
  "timestamp": "2026-03-07T23:45:00Z",
  "nivel": "info",
  "mensaje": "Muestreo completado",
  "contexto": {
    "cpu": 21.4,
    "memoria": 58.2,
    "disco": 71.8
  }
}
```

### Campos

| Campo | Tipo | Descripción |
|-------|------|-------------|
| `timestamp` | string (ISO 8601) | Fecha y hora del evento en UTC |
| `nivel` | string | Nivel de log: `debug`, `info`, `warn`, `error` |
| `mensaje` | string | Descripción del evento |
| `contexto` | object | Datos adicionales del evento (opcional) |

---

## Ejemplos de salida (ilustrativos)

### Nivel info — muestreo completado

```json
{"timestamp":"2026-03-07T23:45:00Z","nivel":"info","mensaje":"Muestreo completado","contexto":{"cpu":21.4,"memoria":58.2,"disco":71.8}}
```

### Nivel warn — uso elevado de CPU

```json
{"timestamp":"2026-03-07T23:45:10Z","nivel":"warn","mensaje":"Uso de CPU elevado","contexto":{"cpu":91.2,"umbral":90.0}}
```

### Nivel error — fallo de escritura en base de datos

```json
{"timestamp":"2026-03-07T23:45:20Z","nivel":"error","mensaje":"Error al escribir en la base de datos","contexto":{"ruta_db":"ChuspaPulse.db","error":"disk full"}}
```

---

## Integración con agregadores de logs (prevista)

Las siguientes configuraciones solo serían útiles cuando ChuspaPulse emita logs en JSON; con la versión actual no encontrarían ese formato.

### Loki (con Promtail)

Configuración mínima de Promtail para recolectar el log de ChuspaPulse:

```yaml
scrape_configs:
  - job_name: ChuspaPulse
    static_configs:
      - targets:
          - localhost
        labels:
          app: ChuspaPulse
          __path__: /var/log/ChuspaPulse.log
    pipeline_stages:
      - json:
          expressions:
            nivel: nivel
            mensaje: mensaje
            timestamp: timestamp
      - labels:
          nivel:
      - timestamp:
          source: timestamp
          format: RFC3339
```

### Filebeat

Configuración mínima de Filebeat para recolectar el log de ChuspaPulse:

```yaml
filebeat.inputs:
  - type: log
    enabled: true
    paths:
      - /var/log/ChuspaPulse.log
    json.keys_under_root: true
    json.add_error_key: true
    json.message_key: mensaje

output.elasticsearch:
  hosts: ["localhost:9200"]
```

---

## Notas

- El log en modo JSON se escribiría una línea por evento (NDJSON).
- Si `log_formato` no estuviera definido, ChuspaPulse usaría texto plano por defecto.
- El nivel de log se controla con `nivel_log` en `ChuspaPulse.toml`.