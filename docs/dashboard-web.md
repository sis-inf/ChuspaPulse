# Dashboard web embebido

> ⚠️ **Función prevista; no implementada.** El endpoint `GET /` no existe en la versión actual de ChuspaPulse y no hay ningún dashboard web incluido. Este documento describe el diseño previsto. Estado: [roadmap](roadmap.md#funciones-previstas-no-implementadas).

## Introducción

Está previsto que ChuspaPulse incluya un dashboard web básico, servido desde el endpoint `GET /`, que ofrecería una interfaz HTML sencilla para consultar el estado del sistema y acceder rápidamente a los principales endpoints de monitoreo, sin necesidad de herramientas externas.

Este dashboard funcionaría como punto de partida: los desarrolladores podrían personalizarlo o reemplazarlo por una interfaz más completa según la necesidad del proyecto.

---

# Endpoints disponibles hoy

Mientras el dashboard no exista, el estado del sistema se consulta directamente por los endpoints HTTP actuales: `/health`, `/ready`, `/version`, `/config`, `/alerts`, `/alerts/history`, `/metrics`, `/metrics/history` y `/metrics/prometheus`.

---

# ¿Qué mostraría el dashboard? (previsto)

La página principal presentaría información básica del sistema y enlaces rápidos a los endpoints disponibles del servicio.

Entre los elementos que podría mostrar se encuentran:

- Estado general del sistema.
- Enlaces a los endpoints HTTP disponibles.
- Actualización periódica de métricas mediante solicitudes `fetch`.
- Información de monitoreo obtenida desde el servidor.

El contenido se generaría dinámicamente consultando los endpoints del servicio.

---

# Actualización en tiempo real (previsto)

El dashboard utilizaría la API Fetch de JavaScript para solicitar información al servidor sin necesidad de recargar la página.

De esta forma el usuario podría visualizar cambios en el estado del sistema de forma automática.

Un flujo simplificado del diseño previsto es el siguiente:

```text
Navegador
      │
      ▼
GET /
      │
      ▼
Dashboard HTML
      │
      ▼
fetch()
      │
      ▼
Endpoints HTTP
      │
      ▼
Respuesta JSON
      │
      ▼
Actualización de la página
```

---

# Ejemplo de consulta

Un desarrollador puede consultar directamente un endpoint utilizando `curl`. El endpoint `/metrics` sí está disponible en la versión actual.

```bash
curl http://localhost:8080/metrics
```

La respuesta podría ser similar a la siguiente (ilustrativa; el formato real puede variar):

```json
{
  "cpu": 18.4,
  "memoria": 43.7,
  "procesos": 132,
  "estado": "OK"
}
```

---

# Personalización del dashboard (previsto)

El dashboard podría extenderse de distintas maneras.

Por ejemplo:

- Agregar nuevas tarjetas de información.
- Mostrar gráficos de CPU o memoria.
- Incorporar indicadores de alertas.
- Añadir tablas con procesos activos.
- Mostrar el historial de métricas.

También sería posible modificar el intervalo de actualización para adaptarlo a las necesidades del sistema.

---

# Reemplazar el dashboard

Si una aplicación requiere una interfaz más avanzada, el dashboard embebido podría sustituirse por otra implementación.

Algunas opciones son:

- Integrar un frontend desarrollado con React.
- Utilizar Vue o Angular.
- Conectar un dashboard de Grafana.
- Crear una interfaz HTML personalizada.

Mientras los endpoints HTTP permanezcan compatibles, el resto del sistema no necesita modificarse.

---

# Recomendaciones

Se recomienda:

- Mantener los endpoints estables.
- Evitar consultas excesivamente frecuentes.
- Manejar errores de conexión en las llamadas `fetch`.
- Mostrar mensajes claros cuando el servidor no responda.

---

# Conclusión

El dashboard web embebido ofrecería una forma sencilla de visualizar el estado del sistema desde un navegador. Su diseño, además, permitiría que cualquier desarrollador lo extienda o lo reemplace por una solución más completa sin necesidad de modificar la lógica principal de ChuspaPulse.