# Configuración de CORS

> ⚠️ **Función prevista; no implementada.** La clave `cors_origin` no se lee en la versión actual de ChuspaPulse y el servidor no envía cabeceras CORS. Este documento describe la configuración prevista y los ejemplos no funcionan todavía. Estado: [roadmap](roadmap.md#funciones-previstas-no-implementadas).

## ¿Qué es CORS?

CORS (Cross-Origin Resource Sharing) permite que aplicaciones web alojadas en un origen diferente puedan realizar solicitudes HTTP al servidor.

Esta configuración sería útil cuando se desee consumir la API desde un dashboard web externo.

## Configuración (prevista)

El parámetro previsto `cors_origin` indicaría el origen que tendría permiso para acceder al servidor.

Ejemplo del diseño previsto (aún no funciona):

```text
cors_origin = "http://localhost:3000"
```

En este ejemplo, únicamente la aplicación ejecutándose en `http://localhost:3000` podría realizar solicitudes al servidor.

## Ejemplo desde JavaScript (previsto)

Una vez implementado `cors_origin`, sería posible realizar solicitudes desde otro origen utilizando `fetch`. Mientras tanto, el navegador bloqueará este tipo de solicitudes entre orígenes distintos.

```javascript
fetch("http://localhost:8080/metrics")
  .then((response) => response.json())
  .then((data) => {
    console.log(data);
  })
  .catch((error) => {
    console.error(error);
  });
```

Si el origen desde el que se ejecuta este código coincidiera con el valor configurado en `cors_origin`, la solicitud sería aceptada.

## Limitaciones previstas

En el diseño previsto solo se admitiría un único origen mediante la opción `cors_origin`.

No sería posible configurar una lista de múltiples orígenes autorizados. Si se requiriera permitir otro origen, debería reemplazarse el valor existente por el nuevo origen autorizado.