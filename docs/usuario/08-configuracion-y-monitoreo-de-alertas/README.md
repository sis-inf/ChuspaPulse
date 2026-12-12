# Capítulo 08 — Configuración y monitoreo de alertas
## 1. Propósito y qué aprenderás en este capítulo
En este capítulo veremos cómo configurar las alertas de ChuspaPulse para identificar cuándo el consumo de CPU, memoria RAM o disco supera un límite establecido. También aprenderemos a consultar las alertas activas y revisar su historial mediante ejemplos prácticos.
Para realizar las pruebas necesitamos tener ChuspaPulse compilado, acceso al archivo `pulso.toml` y una terminal con `curl`. También utilizaremos Python 3 para visualizar el historial de manera ordenada.
## 2. Configuración y consulta de alertas paso a paso
### Configurar los umbrales

Primero abrimos el archivo `pulso.toml`, ubicado en la carpeta principal del proyecto. Buscamos la sección `[alertas]`, donde encontramos los siguientes valores:

```toml
[alertas]
cpu_max = 80.0
ram_max = 85.0
disco_max = 90.0
```

| Parámetro | Función |
| --- | --- |
| `cpu_max` | Establece el límite de utilización del procesador. |
| `ram_max` | Establece el límite de utilización de memoria RAM. |
| `disco_max` | Establece el límite de utilización del disco. |

Los valores representan porcentajes. Una alerta se activa cuando el consumo del recurso supera el límite configurado.

Antes de realizar cambios, guardamos una copia de seguridad:

```bash
cp pulso.toml /tmp/pulso-original-1980.toml
```

### Iniciar ChuspaPulse

Desde la carpeta principal del proyecto ejecutamos:

```bash
./build/bin/chuspapulse
```

Con la configuración utilizada, el programa realiza mediciones cada 10 segundos y utiliza el puerto 8080.

Abrimos una segunda terminal sin detener el programa y consultamos las alertas activas:

```bash
curl http://localhost:8080/alerts
```

Para consultar el historial utilizamos:

```bash
curl http://localhost:8080/alerts/history
```

El historial admite los parámetros `limite` y `offset`. El primero permite seleccionar entre 1 y 1000 registros y el segundo permite omitir registros desde el inicio de la consulta.

### Interpretación de los estados

- Normal: el consumo no supera el umbral establecido.
- Activa: el consumo supera el umbral configurado.
- Recuperada: el consumo deja de superar el umbral.

Cuando una alerta se recupera, deja de aparecer en `/alerts`, pero su registro permanece en el historial. El sistema registra cada activación y no repite el registro mientras la alerta continúa activa.

## 3. Ejemplos prácticos

Las siguientes pruebas fueron realizadas en GitHub Codespaces, utilizando una rama creada desde `dev`.

### Ejemplo 1. Consulta sin alertas activas

Para esta primera prueba configuramos los tres umbrales al 100 %.

```toml
[alertas]
cpu_max = 100.0
ram_max = 100.0
disco_max = 100.0
```

1. Guardamos los cambios en `pulso.toml`.
2. Iniciamos ChuspaPulse:

   ```bash
   ./build/bin/chuspapulse
   ```

3. Después del muestreo, abrimos una segunda terminal y ejecutamos:

   ```bash
   curl http://localhost:8080/alerts
   ```
Obtuvimos el siguiente resultado:

```json
{
  "alerts": []
}
```
![Consulta de alertas sin registros activos](./captura-01-sin-alertas.png)

En la captura podemos observar que la lista `alerts` está vacía. Esto significa que ninguno de los recursos superó los límites establecidos durante la consulta.

### Ejemplo 2. Activación de una alerta de RAM

En esta segunda prueba disminuimos el umbral de memoria RAM al 1 % para generar una alerta sin necesidad de sobrecargar el equipo.

1. Detenemos el programa con `Ctrl + C`.
2. Modificamos la sección de alertas:

   ```toml
   [alertas]
   cpu_max = 100.0
   ram_max = 1.0
   disco_max = 100.0
   ```

3. Guardamos el archivo y ejecutamos nuevamente:

   ```bash
   ./build/bin/chuspapulse
   ```
4. Consultamos las alertas desde la segunda terminal:

   ```bash
   curl http://localhost:8080/alerts
   ```

El resultado obtenido fue:
```json
{
  "alerts": [
    {
      "id": 2,
      "message": "Alerta: ram > 1.000000",
      "timestamp": "2026-12-06T05:06:14Z"
    }
  ]
}
```
![Alerta activa de RAM al superar el umbral del uno por ciento](./captura-02-alerta-activa.png)

En esta captura se observa una alerta de RAM con identificador 2. El mensaje indica que el consumo de memoria superó el 1 %. El campo `timestamp` muestra la fecha y hora de la medición en UTC.

5. Consultamos el historial de alertas:

   ```bash
   curl http://localhost:8080/alerts/history
   ```

Durante la prueba se produjo una reconexión de Codespaces, por lo que iniciamos nuevamente ChuspaPulse y consultamos el registro más reciente:

```bash
curl -sS "http://localhost:8080/alerts/history?limite=1" | python3 -m json.tool
```
Obtuvimos el siguiente resultado:

```json
[
    {
        "id": 2,
        "mensaje": "Alerta: ram > 1.000000",
        "metrica": "ram",
        "timestamp": 1796534131,
        "umbral": 1.0,
     "valor": 22.7915170884367
    }
]
```

![Registro histórico de una alerta de RAM con consumo del 22.79 por ciento](./captura-03-historial-alertas.png)

En la captura observamos que el consumo de memoria RAM fue aproximadamente del 22.79 %, superando el límite del 1 %.
El campo `id` identifica el registro histórico, `metrica` indica el recurso monitoreado, `timestamp` representa la fecha en segundos Unix, `umbral` muestra el límite establecido y `valor` indica el consumo registrado durante la activación.

Este registro corresponde a una nueva activación después del reinicio del programa. Con esta prueba comprobamos que las alertas se generan y se almacenan en el historial.

Al finalizar, detenemos ChuspaPulse con `Ctrl + C` y restauramos la configuración original:
```bash
cp /tmp/pulso-original-1980.toml pulso.toml
```
## 4. Errores frecuentes y consejos prácticos

| Problema | Solución |
| --- | --- |
| No aparecen alertas. | Verificar que el consumo supere el umbral configurado. |
| Aparece `Connection refused`. | Comprobar que ChuspaPulse esté ejecutándose y que el puerto sea correcto. |
| Los cambios no se aplican. | Guardar `pulso.toml` y reiniciar el programa. |
| El historial no muestra registros. | Verificar que se haya producido una activación y revisar la configuración de almacenamiento. |
| La consulta devuelve un error 400. | Consultar `/alerts` sin parámetros y utilizar valores válidos de `limite` y `offset` en el historial. |
Se recomienda establecer umbrales adecuados para cada equipo. Los valores bajos utilizados en estos ejemplos son únicamente para realizar pruebas. Al finalizar, debemos recuperar la configuración original.

## 5. Navegación del manual

- [Capítulo anterior — Consulta de historial y SQLite](../07-consulta-de-historial-y-sqlite/README.md)
- [Índice del manual de usuario](../README.md)
- [Capítulo siguiente — Exportación y formatos de salida](../09-exportacion-y-formatos-de-salida/README.md)
