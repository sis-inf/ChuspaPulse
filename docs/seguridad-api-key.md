# Seguridad mediante API key

> ⚠️ **Función prevista; no implementada.** La clave `api_key` no se lee en la versión actual de ChuspaPulse y los endpoints HTTP no exigen autenticación. Este documento describe la configuración prevista y los ejemplos no funcionan todavía. Estado: [roadmap](roadmap.md#funciones-previstas-no-implementadas).

## Introducción

Está previsto que ChuspaPulse permita habilitar una autenticación opcional mediante una API key para proteger los endpoints HTTP. Cuando esta opción estuviera configurada, los clientes deberían autenticarse enviando la clave correspondiente en cada solicitud.

## Configuración (prevista)

La API key se configuraría en el archivo `ChuspaPulse.toml`.

Ejemplo del diseño previsto (aún no funciona):

```text
[servidor]
api_key = "mi_api_key_segura"
```

`"mi_api_key_segura"` sería reemplazada por la clave que se desee utilizar.

## Autenticación (prevista)

Los clientes deberían enviar el siguiente encabezado HTTP en cada solicitud protegida:

```text
Authorization: Bearer <api_key>
```

Donde `<api_key>` correspondería al valor configurado en `ChuspaPulse.toml`.

## Endpoints exceptuados (previsto)

El siguiente endpoint permanecería accesible sin autenticación:

* `/health`

Esto permitiría realizar verificaciones del estado del servicio incluso cuando la autenticación mediante API key estuviera habilitada.

## Ejemplo de petición autenticada (previsto)

Ejemplo del diseño previsto (aún no funciona):

```text
curl -H "Authorization: Bearer mi_api_key_segura" http://localhost:8080/metrics
```