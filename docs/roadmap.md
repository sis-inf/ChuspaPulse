# Roadmap de ChuspaPulse

## Módulo: Collectors

| Funcionalidad | Estado | Dificultad | Good First Issue |
|--------------|---------|------------|------------------|
| CPU | Completada | Baja | Sí |
| RAM | Completada | Baja | Sí |
| Disco | En desarrollo | Baja | Sí |
| Red | En desarrollo | Media | No |
| Temperatura | Planificada | Media | Sí |
| Uptime | Planificada | Baja | Sí |
| Load Average | Planificada | Media | No |
| Procesos | Planificada | Alta | No |

Pendientes:
- Completar la implementación de Disco y Red con la integración de ICollector. Referencia: #1.

## Módulo: Formatters

| Funcionalidad | Estado | Dificultad | Good First Issue |
|--------------|---------|------------|------------------|
| JSON | Completada | Baja | Sí |
| Prometheus | Planificada | Media | No |
| CSV | Completada | Baja | Sí |
| Text | Planificada | Baja | Sí |

## Módulo: HTTP

| Funcionalidad | Estado | Dificultad | Good First Issue |
|--------------|---------|------------|------------------|
| Metrics | En desarrollo | Media | No |
| History | Planificada | Media | No |
| Health | Completada | Baja | Sí |
| Config | Planificada | Media | Sí |
| Alerts | Planificada | Media | No |

## Módulo: Storage

| Funcionalidad | Estado | Dificultad | Good First Issue |
|--------------|---------|------------|------------------|
| Almacenamiento local | En desarrollo | Media | No |
| Persistencia histórica | Planificada | Alta | No |

## Módulo: Alertas

| Funcionalidad | Estado | Dificultad | Good First Issue |
|--------------|---------|------------|------------------|
| Sistema de alertas | En desarrollo | Media | No |
| Reglas personalizadas | Planificada | Alta | No |
| Notificaciones | Planificada | Alta | No |

Pendientes:
- Completar la integración del sistema de alertas. Referencias: #12, #13 y #14.

## Módulo: Plataformas

| Funcionalidad | Estado | Dificultad | Good First Issue |
|--------------|---------|------------|------------------|
| Soporte macOS | Planificada | Alta | No |

Pendientes:
- Implementar soporte para macOS. Referencia: #5.

## Funciones previstas (no implementadas)

Funciones descritas en la documentación que aún no existen en el código. Cada documento enlazado lo indica con un aviso al inicio.

| Funcionalidad | Estado | Documento | Issue |
|---------------|--------|-----------|-------|
| Modo watch (`--watch`) | Planificada | [watch-mode.md](watch-mode.md) | Sin issue aún |
| Dashboard web (`GET /`) | Planificada | [dashboard-web.md](dashboard-web.md) | Sin issue aún |
| CORS (`cors_origin`) | Planificada | [cors.md](cors.md) | Sin issue aún |
| API key (`api_key`) | Planificada | [seguridad-api-key.md](seguridad-api-key.md) | Sin issue aún |
| TLS (`tls_cert_path`, `tls_key_path`) | Planificada | [seguridad-tls.md](seguridad-tls.md) | Sin issue aún |
| Logging JSON (`log_formato`) | Planificada | [guia-logging-estructurado.md](guia-logging-estructurado.md) | Sin issue aún |
| Auto-monitoreo del agente | Planificada | [auto-monitoreo-agente.md](auto-monitoreo-agente.md) | Sin issue aún |
| Webhooks de alertas y reglas con `[[alertas.reglas]]` | Planificada | [casos-de-uso-avanzados.md](casos-de-uso-avanzados.md) | Sin issue aún |
| Retención de datos y downsampling (`retencion_dias`) | Planificada | [casos-de-uso-avanzados.md](casos-de-uso-avanzados.md) | Sin issue aún |
| Exportación en formato Influx | Planificada | [casos-de-uso-avanzados.md](casos-de-uso-avanzados.md) | Sin issue aún |

## Leyenda

### Estados

- Completada
- En desarrollo
- Planificada

### Dificultad

- Baja
- Media
- Alta

### Good First Issue

Indica si una tarea es adecuada para nuevos contribuidores