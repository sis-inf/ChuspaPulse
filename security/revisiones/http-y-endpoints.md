# Auditoría de seguridad de los endpoints HTTP

## 1. Objetivo y alcance

Esta revisión analiza la superficie HTTP de ChuspaPulse: los ocho handlers de
`src/http/` y las rutas registradas en `src/main.cpp`. El objetivo es identificar
riesgos en la validación de entradas, los límites de respuesta, la información
expuesta, las cabeceras de seguridad y el binding de red por defecto.

La auditoría es estática, sobre el código de la rama `dev`, y no requiere
autenticación para reproducir las peticiones descritas.

### 1.1 Inventario de endpoints

| Método y ruta | Implementación | Parámetros | Datos expuestos |
|---|---|---|---|
| `GET /health` | `src/main.cpp:321-329`, `src/http/handler_health.cpp:270-274` | Ninguno aplicado en la práctica | Estado, uptime, versión y hostname |
| `GET /ready` | `src/main.cpp:332-343`, `src/http/handler_health.cpp:276-281` | Ninguno aplicado en la práctica | Estado de storage y sampler |
| `GET /version` | `src/main.cpp:350-375`, `src/http/handler_version.cpp:7-9` | Rechaza cualquier parámetro | Versión de la aplicación |
| `GET /config` | `src/main.cpp:376-378`, `src/http/handler_config.cpp:38-51` | No valida parámetros | Intervalo, puerto, nivel de log, formato y versión |
| `GET /alerts` | `src/main.cpp:381-397`, `src/http/handler_alerts.cpp:73-105` | Rechaza cualquier parámetro | Alertas activas |
| `GET /metrics` | `src/http/handler_metrics.cpp:14-65` | Rechaza cualquier parámetro | Último snapshot en formato Prometheus |
| `GET /metrics/history` | `src/http/handler_history.cpp:40-103` | `desde`, `hasta`, `limite` | Historial de snapshots |
| `GET /metrics/prometheus` | `src/http/handler_prometheus.cpp:25-63` | Rechaza cualquier parámetro | Último snapshot en formato Prometheus |
| `GET /alerts/history` | `src/http/handler_alerts_history.cpp:33-90` | `limite`, `offset` | Historial de alertas |

No existe middleware de autenticación, autorización, TLS ni limitación de tasa
en `src/main.cpp` ni en `src/http/`: las rutas se registran directamente sobre
`httplib::Server` entre las líneas 320 y 409 de `src/main.cpp`.

## 2. Hallazgos

### H-01 · Binding en todas las interfaces sin autenticación ni TLS · **Crítico**

**Evidencia**

- El host por defecto es `0.0.0.0` y el puerto `8080`:
  `src/config/config.hpp:50-53`.
- El valor también se documenta como comportamiento esperado en
  `pulso.toml:13-19`.
- La variable de entorno `CHUSPAPULSE_SERVIDOR_HOST` se aplica sin validar el
  valor ni restringirlo a loopback: `src/config/config.cpp:71-80`.
- El servidor escucha en ese host sin ninguna capa de autenticación:
  `src/main.cpp:412-420`.
- No hay configuración TLS/certificados en `src/` (no aparecen `ssl`, `tls`,
  `cert_file` ni equivalentes fuera del nombre `tls_query_actual` de
  `src/http/handler_health.cpp:24`).

**Riesgo**

Cualquier cliente con conectividad al puerto 8080 puede consultar métricas del
host, alertas y configuración. En un despliegue conectado a una red compartida
esto permite reconocimiento y recolección de información sin credenciales. Si
el puerto se publica accidentalmente más allá de la red local, la exposición es
directa.

**Recomendación**

1. Cambiar el valor por defecto a `127.0.0.1` en `src/config/config.hpp:51` y en
   `pulso.toml:16`, y exigir una opción explícita para escuchar en `0.0.0.0`.
2. Terminar TLS en un reverse proxy y no exponer `httplib` directamente.
3. Añadir autenticación (token o mTLS) para endpoints de administración y, como
   mínimo, para `/config` y los historiales.
4. Documentar el despliegue con firewall o `NetworkPolicy` que limite el acceso
   al puerto.

### H-02 · Ausencia de limitación de tasa y límites de respuesta elevados · **Alto**

**Evidencia**

- `/metrics/history` admite `limite` hasta 10000 y por defecto 1000:
  `src/http/handler_history.cpp:52`, `src/http/handler_history.cpp:76-82`.
- La consulta y serialización de todo ese historial ocurre en la misma petición:
  `src/http/handler_history.cpp:84-94`.
- `/alerts/history` admite hasta 1000 registros por petición:
  `src/http/handler_alerts_history.cpp:51-63` y
  `src/http/handler_alerts_history.cpp:65-81`.
- `/metrics` y `/metrics/prometheus` serializan el último snapshot completo sin
  límite de series: `src/http/handler_metrics.cpp:32-43` y
  `src/http/handler_prometheus.cpp:43-47`.
- No se configura `set_payload_max_length`, timeouts ni un limitador de
  concurrencia en `src/main.cpp:314-420`.

**Riesgo**

Un cliente puede solicitar repetidamente el historial máximo y forzar consultas
SQLite, asignación de memoria y serialización JSON. Varias peticiones
concurrentes pueden degradar el servicio o agotar recursos (denegación de
servicio por agotamiento). El snapshot Prometheus también puede crecer con el
número de colectores o etiquetas.

**Recomendación**

1. Reducir los máximos (por ejemplo, 1000 para `/metrics/history` y 200 para
   `/alerts/history`) o aplicar paginación obligatoria.
2. Añadir un límite de concurrencia y timeouts explícitos en el servidor.
3. Limitar la tasa por IP o por token en el reverse proxy.
4. Considerar compresión y `Cache-Control: no-store` para no amplificar el
   costo de respuestas grandes.

### H-03 · `/config` expone metadatos de ejecución y no valida la query · **Medio**

**Evidencia**

- La ruta ignora la petición y responde siempre con la configuración activa:
  `src/main.cpp:376-378`.
- La serialización incluye `interval_ms`, `http_port`, `log_level`,
  `output_format` y `version`: `src/http/handler_config.cpp:38-51`.
- No se rechazan parámetros de consulta, a diferencia de `/version`
  (`src/main.cpp:354-361`) o `/alerts` (`src/main.cpp:385-397`).

**Riesgo**

Aunque no se exponen rutas de base de datos, umbrales ni credenciales, la
combinación de versión, puerto y niveles de log facilita el fingerprinting y la
preparación de ataques dirigidos. Aceptar parámetros no soportados también
oculta errores de integración en los clientes.

**Recomendación**

1. Exponer solo los campos estrictamente necesarios o eliminar `/config` de la
   superficie pública.
2. Restringir la ruta a loopback o a una red de administración.
3. Rechazar explícitamente cualquier query string con 400, igual que
   `/version` y `/alerts`.
4. Documentar el contrato en `docs/api-openapi.yaml`.

### H-04 · La validación de query de `/health` y `/ready` no está conectada · **Medio**

**Evidencia**

- `establecerQueryStringActual()` guarda la query en un `thread_local`
  (`src/http/handler_health.cpp:245-247`), pero no se invoca desde
  `src/main.cpp`.
- Las rutas de `src/main.cpp:321-343` registran lambdas que ignoran
  `httplib::Request`; por tanto `handleHealth()` y `handleReadiness()` leen un
  `tls_query_actual` vacío (`src/http/handler_health.cpp:270-281`).
- Como consecuencia, `validarQueryString()` (`src/http/handler_health.cpp:64-123`)
  nunca recibe la query real y los 400 documentados no se producen en HTTP.
- Además, `handleHealth()` descarta el estado calculado y devuelve solo el
  cuerpo (`src/http/handler_health.cpp:270-274`), por lo que un error interno se
  enviaría con HTTP 200.

**Riesgo**

La validación existe y está probada a nivel de función, pero no protege el
endpoint real. Un cliente puede enviar query strings arbitrarias sin recibir
400, y las comprobaciones de salud pueden reportar 200 aunque el cuerpo indique
error, afectando a probes y sistemas de monitoreo.

**Recomendación**

1. Pasar `req.target` o `req.params` directamente a los handlers y eliminar el
   estado `thread_local`.
2. Propagar el `status` de `ResultadoReadiness` en la ruta `/health`, como ya se
   hace en `/ready` (`src/main.cpp:341-342`).
3. Añadir pruebas de integración que envíen query inválida a `/health` y
   `/ready` y verifiquen el código HTTP.

### H-05 · Las respuestas 500 de `/health` y `/ready` exponen `ex.what()` · **Medio**

**Evidencia**

- `/health` devuelve el mensaje de la excepción al cliente:
  `src/http/handler_health.cpp:165-167`.
- `/ready` hace lo mismo: `src/http/handler_health.cpp:234-236`.
- El resto de handlers usan mensajes genéricos, por ejemplo
  `src/http/handler_history.cpp:96-101`,
  `src/http/handler_alerts_history.cpp:83-88` y
  `src/http/handler_metrics.cpp:45-58`.

**Riesgo**

`ex.what()` puede incluir rutas internas, nombres de archivos, detalles de
SQLite o mensajes del sistema operativo. Es una fuga de información útil para un
atacante y rompe la consistencia del contrato de errores.

**Recomendación**

1. Registrar el detalle con el logger y devolver siempre
   `{"error":"error interno"}` al cliente.
2. Unificar la construcción de errores en un helper común.
3. Añadir pruebas que verifiquen que el cuerpo no contiene el texto de la
   excepción.

### H-06 · Ausencia de cabeceras de seguridad · **Medio**

**Evidencia**

- No se encuentra ninguna llamada a `set_header` en `src/`.
- Las respuestas se envían con `res.set_content(...)` y el `Content-Type`
  correspondiente, pero sin cabeceras adicionales:
  `src/main.cpp:321-409` y `src/http/*.cpp`.

**Riesgo**

Los navegadores pueden interpretar contenido de forma laxa, cachear métricas
sensibles o aplicar políticas de referencia no deseadas. La ausencia de
`X-Content-Type-Options` y de una política de caché explícita aumenta la
superficie ante clientes intermedios y proxies.

**Recomendación**

Añadir, como mínimo, en un `set_post_routing_handler` o en cada respuesta:

- `X-Content-Type-Options: nosniff`
- `Cache-Control: no-store` para `/config`, `/metrics*`, `/alerts*` y `/health`
- `Content-Security-Policy: default-src 'none'` para respuestas JSON/texto
- `Referrer-Policy: no-referrer`
- HSTS solo cuando TLS esté terminado correctamente

No habilitar CORS salvo que exista un cliente web con origen conocido y
necesidad documentada.

### H-07 · `/metrics/history` ignora parámetros desconocidos · **Bajo**

**Evidencia**

- El contrato indica que cualquier otro parámetro se ignora:
  `src/http/handler_history.hpp:20`.
- La implementación solo comprueba repeticiones y valida `desde`, `hasta` y
  `limite`; el resto no se rechaza: `src/http/handler_history.cpp:54-82`.

**Riesgo**

Un error tipográfico como `limitee=10` no produce error y el cliente recibe el
límite por defecto (1000), lo que puede aumentar el volumen de respuesta sin que
el llamador lo advierta. Es también una inconsistencia con `/alerts/history`,
que sí rechaza parámetros no soportados
(`src/http/handler_alerts_history.cpp:43-49`).

**Recomendación**

Rechazar con 400 cualquier clave distinta de `desde`, `hasta` y `limite`, y
actualizar la documentación del handler y el OpenAPI.

### H-08 · Reflejo de valores de query en mensajes y logs de health · **Bajo**

**Evidencia**

- Los mensajes de error incorporan el nombre y el valor enviados por el cliente:
  `src/http/handler_health.cpp:92`, `:98`, `:103`, `:108` y `:112`.
- Esos mensajes se escriben en `stderr`: `src/http/handler_health.cpp:130` y
  `:179`.
- El JSON de respuesta se escapa con `escaparJson()` (`src/http/handler_health.cpp:26-48`),
  pero el texto se sigue reflejando y registrando.

**Riesgo**

Aunque la validación rechaza caracteres de control antes de registrar
(`src/http/handler_health.cpp:75-80`), el reflejo de valores facilita inyección
de contenido en clientes que no escapan correctamente y ensucia los logs. La
ruta afectada hoy no está conectada (ver H-04), pero el problema se activaría al
conectarla.

**Recomendación**

Devolver mensajes genéricos que indiquen el parámetro inválido sin repetir el
valor, y registrar los detalles con el logger estructurado en lugar de `stderr`.

## 3. Controles positivos observados

- `/version` rechaza cualquier query string antes de responder:
  `src/main.cpp:354-361`.
- `/alerts` rechaza cualquier parámetro y centraliza la respuesta de error:
  `src/main.cpp:385-397` y `src/http/handler_alerts.cpp:73-105`.
- `/metrics` y `/metrics/prometheus` rechazan parámetros y devuelven errores
  genéricos: `src/http/handler_metrics.cpp:19-59` y
  `src/http/handler_prometheus.cpp:34-56`.
- `/metrics/history` usa `std::from_chars` y exige que se consuma todo el texto,
  lo que rechaza sufijos y espacios: `src/http/handler_history.cpp:13-27`.
- `/metrics/history` detecta parámetros repetidos y valida rangos:
  `src/http/handler_history.cpp:54-82`.
- `/alerts/history` aplica lista blanca de parámetros y valida `limite` y
  `offset`: `src/http/handler_alerts_history.cpp:43-63`.
- `/health` limita la query a 512 caracteres y rechaza caracteres de control o
  espacios sin codificar: `src/http/handler_health.cpp:71-80`.
- Los handlers con JSON usan `nlohmann::json` o helpers de escape, evitando
  concatenación directa de valores no confiables en el cuerpo:
  `src/http/handler_history.cpp:29-36`,
  `src/http/handler_alerts_history.cpp:25-29` y
  `src/http/handler_health.cpp:26-62`.

## 4. Resumen de severidad

| ID | Severidad | Hallazgo |
|---|---|---|
| H-01 | Crítico | Binding `0.0.0.0` por defecto sin autenticación ni TLS |
| H-02 | Alto | Sin limitación de tasa y límites de respuesta elevados |
| H-03 | Medio | `/config` expone metadatos y no valida la query |
| H-04 | Medio | Validación de query de `/health` y `/ready` no conectada; `/health` pierde el status |
| H-05 | Medio | Respuestas 500 de health exponen `ex.what()` |
| H-06 | Medio | Ausencia de cabeceras de seguridad |
| H-07 | Bajo | `/metrics/history` ignora parámetros desconocidos |
| H-08 | Bajo | Reflejo de valores de query en mensajes y logs de health |

## 5. Recomendaciones priorizadas

1. **Inmediato:** cambiar el binding por defecto a loopback y documentar la
   exposición en red como decisión explícita.
2. **Inmediato:** añadir autenticación o mTLS si el agente se despliega fuera de
   localhost, y terminar TLS en un reverse proxy.
3. **Corto plazo:** reducir los límites de historial, añadir timeouts y limitar
   la concurrencia o la tasa de peticiones.
4. **Corto plazo:** conectar la validación de query de `/health` y `/ready`,
   propagar el status y dejar de devolver `ex.what()`.
5. **Corto plazo:** añadir cabeceras de seguridad comunes y restringir
   `/config`.
6. **Mediano plazo:** unificar el rechazo de parámetros desconocidos y ampliar
   las pruebas de integración de errores HTTP.

## 6. Checklist para futuros endpoints HTTP

- [ ] La ruta es de solo lectura (`GET`) salvo necesidad justificada.
- [ ] Requiere autenticación si expone configuración, historiales o datos del host.
- [ ] El binding por defecto es loopback; la exposición en red es explícita.
- [ ] TLS se termina en un reverse proxy y no se sirve HTTP en claro fuera de localhost.
- [ ] Se aplica una lista blanca de parámetros; los desconocidos y repetidos se rechazan con 400.
- [ ] Todo parámetro numérico tiene tipo, mínimo, máximo y valor por defecto documentados.
- [ ] Toda lista tiene paginación o un límite máximo acotado.
- [ ] Se aplican timeouts, límite de tamaño de petición y control de concurrencia o tasa.
- [ ] La respuesta usa `application/json` o el `Content-Type` correcto y no refleja datos internos.
- [ ] Los errores 500 devuelven un mensaje genérico; el detalle va solo al log.
- [ ] Se añaden cabeceras `X-Content-Type-Options`, `Cache-Control` y una CSP restrictiva.
- [ ] No se habilitan CORS ni métodos adicionales sin una necesidad documentada.
- [ ] El endpoint y sus códigos 400/413/429/500/503 están en `docs/api-openapi.yaml`.
- [ ] Existen pruebas de integración para entradas inválidas, límites y errores internos.
- [ ] El logging no incluye valores crudos del cliente sin sanear.

## 7. Conclusión

ChuspaPulse ya aplica controles razonables en varios handlers: rechazo de
parámetros no soportados, validación de enteros con `std::from_chars`, límites
superiores en historiales y uso de serializadores JSON. Sin embargo, el riesgo
principal no está en un handler aislado sino en la configuración por defecto:
el servidor escucha en `0.0.0.0`, sin autenticación ni TLS, y sin límites de
tasa. Ese conjunto convierte una herramienta de observabilidad local en una
superficie de exposición de métricas y configuración del host.

Se recomienda priorizar el binding seguro y la autenticación, y después cerrar
las brechas de validación, límites, errores y cabeceras descritas en esta
revisión.
