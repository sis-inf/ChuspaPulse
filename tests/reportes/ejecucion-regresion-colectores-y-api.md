# Ejecución de regresión de colectores, SQLite y API HTTP

Pasaron los 13 casos.

## Entorno

- 26 de diciembre de 2026 · Linux Mint 22.3 x86_64 · Linux 6.14.0-37-generic
- ChuspaPulse 0.1.0 · dev · d73ccdbff7d90b62d4c52296a254bf6521a76529
- CMake 3.28.3, g++ 13.3.0, curl 8.5.0, SQLite 3.45.1, mawk 1.3.4, ss 6.1.0, procps-ng 4.0.4 (free, ps y top), mpstat 12.6.1 y coreutils 9.4 (df, dd, yes y nproc).
- [Plan y funciones auxiliares](../casos/regresion/regresion-colectores-y-api.md). Se compiló con CMake en /tmp/bpulse26. BIN apunta a bin/chuspapulse dentro de esa carpeta. BASE usa 127.0.0.1 y el puerto 18083. arrancar y detener corresponden a A y D, con intervalo de 1000 ms y cinco segundos de arranque.


Se usó una base temporal por caso. En el caso 06 se conservó la misma base durante el reinicio.

## Registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-REG-01 | 20 nombres en ambos formatos, sin diferencias. Tipos counter y gauge. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-01.txt) | — |
| PULSE-REG-02 | Cabecera y ocho columnas correctas. RAM total de 15 324,55 MiB y disco de 233,18 GiB. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-02.txt) | — |
| PULSE-REG-03 | Los totales convertidos desde JSON coinciden con CSV a dos decimales. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-03.txt) | — |
| PULSE-REG-04 | Ambas rutas responden 200 en formato Prometheus con las mismas diez familias. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-04.txt) | — |
| PULSE-REG-05 | HTTP 200, cinco muestras con las diez métricas persistidas. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-05.txt) | — |
| PULSE-REG-06 | El historial pasó de 15 a 25 muestras conservando el mínimo 1798261341. Integridad ok. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-06.txt) | — |
| PULSE-REG-07 | Las tres rutas con parámetros devolvieron 400. /version devolvió 200 y 0.1.0. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-07.txt) | — |
| PULSE-REG-08 | Con umbral de disco en cero se activó la alerta 3 y quedó registrada en el historial. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-08.txt) | — |
| PULSE-REG-09 | Con umbrales en 100, alertas e historial vacíos. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-09.txt) | — |
| PULSE-REG-10 | Cinco peticiones inválidas recibieron 400 y las dos válidas recibieron 200. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-10.txt) | — |
| PULSE-REG-11 | Integridad ok, modo WAL, tablas alerts y snapshots. Esquema esperado, 35 filas y ninguna inválida. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-11.txt) | — |
| PULSE-REG-12 | cpu_max de 150 impidió el arranque con código 1 y dejó el puerto libre. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-12.txt) | — |
| PULSE-REG-13 | Ambas rutas respondieron 200. Los cuerpos se incluyen debajo de la tabla. | Pasa | [Salida](../manuales/evidencias/regresion-colectores-y-api/PULSE-REG-13.txt) | — |

## Respuestas de disponibilidad

    {"status":"ok","uptime_seconds":4,"version":"0.1.0","hostname":"[equipo]"}
    HTTP/1.1 200 OK
    Content-Type: application/json
    {"status":"ready","componentes":{"storage":true,"sampler":true}}
    200

Se omitió el nombre del equipo.
