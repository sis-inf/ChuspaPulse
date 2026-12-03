# Diseño UX/UI: Dashboard web ligero de ChuspaPulse

## 1. Objetivo

Diseñar una interfaz web ligera para visualizar el estado general de ChuspaPulse, consultar métricas del sistema y revisar alertas recientes e históricas.

El dashboard está pensado para ejecutarse en entornos embebidos y servidores con recursos limitados. Por tanto, debe priorizar:

- Bajo consumo de CPU y memoria.
- Carga rápida y actualización periódica.
- Interfaz adaptable a escritorio, tabletas y móviles.
- Accesibilidad y legibilidad.
- Dependencias mínimas, sin frameworks pesados.
- Integración exclusiva con endpoints existentes.

Este documento describe una propuesta de diseño. No implica que la interfaz web ya esté implementada.

## 2. Principios de diseño

### 2.1. Jerarquía visual

La información se organiza en cuatro niveles:

1. **Estado general:** disponibilidad del servicio y estado de los componentes.
2. **Métricas principales:** CPU, RAM, disco y tráfico de red.
3. **Alertas:** eventos activos y su información relevante.
4. **Historial:** registros de métricas y alertas anteriores.

### 2.2. Estilo visual

Se propone una interfaz minimalista:

- Fondo claro y superficies neutras.
- Tarjetas con bordes discretos.
- Tipografía del sistema operativo.
- Iconografía sencilla o etiquetas textuales.
- Animaciones reducidas o inexistentes.
- Actualización parcial de los componentes, evitando recargar toda la página.

## 3. Sistema visual y accesibilidad

### 3.1. Paleta de estados

| Estado | Color propuesto | Código | Uso |
|---|---|---|---|
| Normal | Verde oscuro | `#166534` | Estado saludable |
| Advertencia | Ámbar oscuro | `#92400E` | Atención requerida |
| Crítico | Rojo oscuro | `#B91C1C` | Situación crítica |
| Informativo | Azul oscuro | `#1D4ED8` | Información general |
| Neutro | Gris | `#475569` | Estado desconocido o no informado |

Los colores se utilizan como complemento, nunca como único indicador del estado.

Cada indicador debe incluir texto explícito, por ejemplo:

- `Normal`
- `Advertencia`
- `Crítico`
- `Nivel no informado`

### 3.2. Reglas de accesibilidad

- Mantener contraste suficiente entre texto y fondo.
- No comunicar estados exclusivamente mediante colores.
- Utilizar etiquetas descriptivas en botones y controles.
- Permitir navegación mediante teclado.
- Definir encabezados semánticos.
- Utilizar tablas con encabezados identificables.
- Mostrar mensajes de error comprensibles.
- Evitar actualizaciones visuales que interrumpan la lectura.
- Respetar la preferencia del sistema para reducir movimiento.

## 4. Wireframe de la vista principal

```text
+------------------------------------------------------+
| ChuspaPulse                         Estado: NORMAL   |
+------------------------------------------------------+
| Dashboard                                            |
|                                                      |
| Servicio                                             |
| +--------------------------------------------------+ |
| | Estado: OK       Uptime: --       Version: --     | |
| +--------------------------------------------------+ |
|                                                      |
| Metricas del sistema                                 |
| +----------------+ +----------------+                |
| | CPU            | | RAM            |                |
| | -- %           | | -- %           |                |
| | Estado: --     | | Estado: --     |                |
| +----------------+ +----------------+                |
|                                                      |
| +----------------+ +----------------+                |
| | Disco          | | Red            |                |
| | -- %           | | RX: --         |                |
| | Estado: --     | | TX: --         |                |
| +----------------+ +----------------+                |
|                                                      |
| Alertas                                              |
| +--------------------------------------------------+ |
| | Sin alertas / Alertas activas                    | |
| +--------------------------------------------------+ |
|                                                      |
| Historial                                            |
| +--------------------------------------------------+ |
| | Fecha       | Metrica | Valor | Mensaje           | |
| |-------------|---------|-------|-------------------| |
| | ...         | ...     | ...   | ...               | |
| +--------------------------------------------------+ |
+------------------------------------------------------+
```

Los valores se muestran únicamente cuando el endpoint proporciona datos válidos. Si no existe un snapshot, la interfaz debe indicar que todavía no hay información disponible.

## 5. Componentes del dashboard

### 5.1. Encabezado y estado del servicio

Presenta el nombre del sistema y su disponibilidad.

Datos:

- Estado del servicio.
- Tiempo de actividad (`uptime_seconds`).
- Versión.
- Nombre del host.

Fuente: `GET /health`.

El estado de preparación de los componentes puede consultarse mediante `GET /ready`.

### 5.2. Tarjetas de métricas

Se proponen cuatro tarjetas principales:

**CPU**

- Valor porcentual, si la métrica está disponible.
- Indicador textual de estado.
- Última actualización.

**RAM**

- Valor porcentual, si la métrica está disponible.
- Indicador textual de estado.
- Última actualización.

**Disco**

- Valor porcentual, si la métrica está disponible.
- Indicador textual de estado.
- Última actualización.

**Red**

- Bytes recibidos (RX).
- Bytes transmitidos (TX).
- Diferencia o tasa de transferencia únicamente si existen muestras temporales suficientes.

Las tarjetas representan una propuesta de presentación. Los nombres internos de las métricas no están fijados por el formateador: se obtienen de `snapshot.metricas`.

### 5.3. Alertas

La sección de alertas presenta:

- Identificador.
- Mensaje.
- Fecha y hora.
- Estado o nivel, cuando exista información que permita determinarlo.

Fuente: `GET /alerts`.

La respuesta actual proporciona `id`, `message` y `timestamp`. No proporciona un campo explícito de severidad. Por tanto, no se debe deducir automáticamente que una alerta es crítica o de advertencia sin información adicional del backend.

Cuando no se conozca la severidad, mostrar `Nivel no informado`.

### 5.4. Historial de alertas

Permite revisar los eventos registrados anteriormente.

Columnas:

| Campo | Descripción |
|---|---|
| ID | Identificador de la alerta |
| Fecha | Momento del registro |
| Métrica | Nombre de la métrica relacionada |
| Umbral | Umbral asociado |
| Valor | Valor registrado |
| Mensaje | Descripción del evento |

Fuente: `GET /alerts/history`.

Parámetros admitidos:

- `limite`: cantidad de registros, entre 1 y 1000. Predeterminado: 100.
- `offset`: desplazamiento de resultados. Predeterminado: 0.

Ejemplo:

`GET /alerts/history?limite=50&offset=0`

### 5.5. Historial de métricas

Permite consultar snapshots anteriores.

Fuente: `GET /metrics/history`.

Parámetros admitidos:

- `desde`: marca temporal Unix de inicio. Predeterminado: última hora.
- `hasta`: marca temporal Unix de finalización. Predeterminado: 0.
- `limite`: cantidad máxima de registros, entre 1 y 10000. Predeterminado: 1000.

Ejemplo:

`GET /metrics/history?desde=0&hasta=0&limite=100`

La respuesta depende del formateador configurado en el backend. La interfaz debe respetar el `Content-Type` recibido y no asumir que siempre se devuelve JSON.

## 6. Integración con los endpoints

Cada componente visual debe estar vinculado a una ruta existente.

| Componente | Endpoint | Información |
|---|---|---|
| Estado general | `/health` | Estado, uptime, versión y host |
| Preparación | `/ready` | Estado de componentes |
| Tarjetas de métricas | `/metrics` | Último snapshot en formato Prometheus |
| Exposición Prometheus | `/metrics/prometheus` | Último snapshot en formato Prometheus |
| Alertas activas | `/alerts` | Identificador, mensaje y fecha |
| Historial de métricas | `/metrics/history` | Snapshots históricos |
| Historial de alertas | `/alerts/history` | Registros históricos de alertas |

### 6.1. Consideraciones sobre las métricas

Los endpoints `/metrics` y `/metrics/prometheus` utilizan el formato de exposición de Prometheus:

`text/plain; version=0.0.4`

El formateador:

- Antecede `chuspapulse_` a los nombres.
- Reemplaza caracteres no válidos por guiones bajos.
- Conserva etiquetas válidas.
- Expone cada métrica como `gauge`.
- Devuelve un cuerpo vacío cuando no hay métricas disponibles.

Ejemplo ilustrativo de la estructura:

```text
# HELP chuspapulse_cpu_usage Metrica de chuspapulse
# TYPE chuspapulse_cpu_usage gauge
chuspapulse_cpu_usage 42.5
```

Este ejemplo no establece un nombre obligatorio para las métricas reales. El dashboard debe interpretar los nombres efectivamente recibidos y asociarlos con sus tarjetas cuando exista una correspondencia conocida.

No debe tratar el contenido de `/metrics` como JSON.

### 6.2. Aclaración sobre las rutas de historial

No se debe utilizar una ruta genérica `/history`, ya que no corresponde a un endpoint registrado en el código actual.

Las rutas disponibles son:

- `/metrics/history`
- `/alerts/history`

## 7. Wireframe de la vista móvil

```text
+----------------------------+
| ChuspaPulse                |
| Estado: NORMAL             |
+----------------------------+
| Servicio                   |
| OK                         |
| Uptime: --                 |
+----------------------------+
| CPU                        |
| -- %                       |
| Estado: --                 |
+----------------------------+
| RAM                        |
| -- %                       |
| Estado: --                 |
+----------------------------+
| Disco                      |
| -- %                       |
| Estado: --                 |
+----------------------------+
| Red                        |
| RX: --                     |
| TX: --                     |
+----------------------------+
| Alertas                    |
| Sin alertas                |
+----------------------------+
| Historial                  |
| Fecha                      |
| Métrica                    |
| Valor                      |
| Mensaje                    |
+----------------------------+
```

### 7.1. Comportamiento responsive

**Escritorio**

- Dos o más tarjetas por fila.
- Tabla de historial con todas las columnas.
- Encabezado horizontal.

**Tablet**

- Dos tarjetas por fila.
- Tabla con desplazamiento horizontal cuando sea necesario.
- Separación adecuada entre componentes.

**Móvil**

- Una tarjeta por fila.
- Encabezado compacto.
- Tablas adaptadas o desplazables horizontalmente.
- Botones y controles con áreas táctiles suficientes.
- Sin desplazamiento horizontal de toda la página.

## 8. Estructura propuesta de componentes

La interfaz puede organizarse mediante componentes HTML semánticos:

```text
Dashboard
|
+-- Header
|   +-- Titulo
|   +-- EstadoServicio
|
+-- ServiceOverview
|   +-- HealthStatus
|   +-- Uptime
|   +-- Version
|
+-- MetricsSection
|   +-- MetricCard (CPU)
|   +-- MetricCard (RAM)
|   +-- MetricCard (Disco)
|   +-- MetricCard (Red)
|
+-- AlertsSection
|   +-- AlertList
|   +-- AlertItem
|
+-- HistorySection
    +-- MetricsHistory
    +-- AlertsHistory
```

Los componentes deben ser reutilizables y evitar lógica duplicada.

## 9. Actualización y manejo de errores

Se propone utilizar JavaScript nativo mediante `fetch()` y actualizaciones periódicas.

Recomendaciones:

- Consultar los endpoints sin recargar la página.
- Utilizar un intervalo configurable y moderado.
- Evitar solicitudes simultáneas innecesarias.
- Manejar respuestas HTTP distintas de 200.
- Mostrar un estado de carga inicial.
- Indicar cuándo los datos no están disponibles.
- Mantener el último dato válido cuando una actualización falle, identificándolo como desactualizado.
- No mostrar valores ficticios para sustituir errores.

Estados visuales recomendados:

| Situación | Presentación |
|---|---|
| Cargando | Indicador de carga |
| Datos disponibles | Valores actuales |
| Sin datos | Mensaje informativo |
| Error de conexión | Servicio no disponible |
| Datos desactualizados | Última actualización conocida |

## 10. Tecnologías y restricciones

La propuesta debe utilizar:

- HTML5 semántico.
- CSS3 con Grid y Flexbox.
- JavaScript nativo.
- Fetch API para comunicación HTTP.

Evitar:

- React.
- Angular.
- Vue.
- Bibliotecas pesadas de gráficos.
- Dependencias innecesarias.
- Procesamiento excesivo en el navegador.

El objetivo es mantener una interfaz pequeña, rápida y compatible con entornos embebidos.

## 11. Criterios de aceptación del diseño

- [x] Wireframe de la vista principal.
- [x] Wireframe de las tarjetas de CPU, RAM, disco y red.
- [x] Propuesta de indicadores accesibles para estados normales, advertencias y críticos.
- [x] Diseño de tabla de historial.
- [x] Propuesta de comportamiento responsive para móviles.
- [x] Estructura de componentes visuales.
- [x] Correspondencia entre componentes y endpoints existentes.
- [x] Identificación de las rutas reales de historial.
- [x] Documentación del formato Prometheus y sus limitaciones.
- [x] Consideración de los recursos limitados del sistema.

---

