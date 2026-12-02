# Modo watch

> ⚠️ **Función prevista; no implementada.** La opción `--watch` no existe en la versión actual de ChuspaPulse. Este documento describe el diseño previsto y los ejemplos no funcionan todavía. Estado: [roadmap](roadmap.md#funciones-previstas-no-implementadas).

El modo interactivo `--watch` permitiría visualizar las métricas del sistema en la terminal mediante una tabla que se actualizaría automáticamente.

Este modo está pensado para realizar monitoreo continuo sin necesidad de ejecutar el comando manualmente varias veces.

---

## Uso básico (previsto)

Para iniciar el modo de visualización en vivo, el comando previsto sería (aún no funciona):

```text
ChuspaPulse --watch
```

Al ejecutarse, el modo `--watch` mostraría la información de las métricas actualizada en la terminal.

---

## Configurar el intervalo de actualización (previsto)

El intervalo de actualización podría modificarse mediante la opción `--watch-interval`.

Ejemplo del diseño previsto (aún no funciona):

```text
ChuspaPulse --watch --watch-interval 2000
```

El valor estaría expresado en milisegundos. En este ejemplo:

- `2000` equivale a 2 segundos.
- La tabla se actualizaría cada 2 segundos.

Otro ejemplo del diseño previsto:

```text
ChuspaPulse --watch --watch-interval 5000
```

Actualizaría la información cada 5 segundos.

---

## Opciones previstas

| Opción | Descripción | Ejemplo |
|--------|-------------|---------|
| `--watch` | Activaría el modo interactivo de visualización en vivo | `ChuspaPulse --watch` |
| `--watch-interval <ms>` | Definiría cada cuánto tiempo se actualiza la información | `ChuspaPulse --watch --watch-interval 2000` |

---

## Ejemplo de salida en terminal (ilustrativo)

Con el modo `--watch`, la información se mostraría en una tabla que se actualizaría periódicamente:

```text
+--------------------------------+
|    CHUSPAPULSE - WATCH MODE    |
+--------------------------------+
| Métrica        | Valor         |
+--------------------------------+
| CPU            | 23.5 %        |
| RAM            | 45.0 %        |
| Disco          | 60.0 %        |
+--------------------------------+

Actualización: cada 1000 ms
Presione Ctrl+C para salir
```

La tabla se refrescaría automáticamente utilizando el intervalo configurado.

---

## Ejemplos de uso (previstos)

### Monitoreo con intervalo predeterminado

```text
ChuspaPulse --watch
```

Utilizaría el intervalo establecido por defecto.

---

### Monitoreo con actualización cada 3 segundos

```text
ChuspaPulse --watch --watch-interval 3000
```

La información se actualizaría cada 3000 milisegundos.

---

### Monitoreo con actualización rápida

```text
ChuspaPulse --watch --watch-interval 500
```

Permitiría observar cambios con mayor frecuencia.

---

## Finalizar el modo Watch (previsto)

Para terminar el modo interactivo correctamente se debería utilizar:

```text
Ctrl + C
```

Al recibir la señal de interrupción, el modo watch finalizaría la ejecución y liberaría los recursos utilizados.

Ejemplo ilustrativo:

```text
^C
Finalizando modo watch...
ChuspaPulse detenido correctamente.
```

---

## Recomendaciones

- Utilizar intervalos adecuados según la necesidad de monitoreo.
- Valores demasiado pequeños pueden generar actualizaciones frecuentes y aumentar el consumo de recursos.
- Para finalizar la ejecución siempre se recomienda utilizar `Ctrl + C` en lugar de cerrar la terminal directamente.