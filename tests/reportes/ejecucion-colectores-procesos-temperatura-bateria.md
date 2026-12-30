# Ejecución de procesos, temperatura y batería

De 16 casos, 15 pasaron y 1 falló.

## Entorno

- 26 de diciembre de 2026 · Linux Mint 22.3 x86_64 · Linux 6.14.0-37-generic
- ChuspaPulse 0.1.0 · dev · d73ccdbff7d90b62d4c52296a254bf6521a76529
- CMake 3.28.3, g++ 13.3.0, curl 8.5.0, SQLite 3.45.1, mawk 1.3.4, ss 6.1.0, procps-ng 4.0.4 (free, ps y top), mpstat 12.6.1 y coreutils 9.4 (df, dd, yes y nproc).
- [Plan y funciones auxiliares](../casos/funcionales/colectores-procesos-temperatura-bateria.md). Se compiló con CMake en /tmp/bpulse26. BIN apunta a bin/chuspapulse dentro de esa carpeta. BASE usa 127.0.0.1 y el puerto 18082. arrancar y detener corresponden a A y D, con intervalo de 1000 ms y cinco segundos de arranque.
- Las simulaciones de sensores usaron montajes privados con unshare -Urm.

El arranque del plan añade cinco segundos a la espera del caso 16. La segunda medición diferencia el tiempo total del tiempo adicional. Se anonimizaron nombres de procesos ajenos a la prueba.

## Registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-COL3-01 | Tres métricas de cantidad, 17 en ejecución, 0 bloqueados y 945 en total. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-01.txt) | — |
| PULSE-COL3-02 | 945 frente a 947 hilos y 411 procesos. Diferencia de dos hilos. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-02.txt) | — |
| PULSE-COL3-03 | 17 en JSON y ps frente a 19 en /proc/stat. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-03.txt) | — |
| PULSE-COL3-04 | Sin carga, 0 frente a 0. Durante la prueba de E/S, 0 frente a 1. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-04.txt) | — |
| PULSE-COL3-05 | 20 muestras válidas y ninguna fuera de rango. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-05.txt) | — |
| PULSE-COL3-06 | Al repetir sin cargas concurrentes, HTTP 200, cinco entradas ordenadas y yes en primer lugar. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-06.txt) | — |
| PULSE-COL3-07 | HTTP 200 y 1, 5, 100 y 10 entradas respectivamente. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-07.txt) | — |
| PULSE-COL3-08 | Siete respuestas 400 con el mensaje correspondiente. El servidor siguió activo. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-08.txt) | — |
| PULSE-COL3-09 | HTTP 200 y diez entradas completas con PID positivos y únicos. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-09.txt) | — |
| PULSE-COL3-10 | 89 000 miligrados equivalen a 89 °C en JSON y Prometheus. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-10.txt) | — |
| PULSE-COL3-11 | Sin sensor se omite la temperatura y se emite un aviso. El resto sigue disponible sin valores inválidos. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-11.txt) | — |
| PULSE-COL3-12 | Sin batería se omiten sus métricas y se emite un aviso. Se conserva procesos.total. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-12.txt) | — |
| PULSE-COL3-13 | BAT0 al 100 %, estado Full y cargando en 0. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-13.txt) | — |
| PULSE-COL3-14 | Las cuatro entradas inválidas produjeron avisos sin publicar temperatura ni abortar. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-14.txt) | — |
| PULSE-COL3-15 | 0, 45,678 y 150 °C aceptados. 150,001 °C descartados. | Pasa | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-15.txt) | — |
| PULSE-COL3-16 | El servicio respondió 200 sin errores y SQLite dio ok. Se guardaron 35 filas frente a las 25–31 esperadas tras 5 s de arranque y 30 s de espera. Con 30 s totales se obtuvieron 30 filas. | Falla | [Salida](../manuales/evidencias/colectores-procesos-temperatura-bateria/PULSE-COL3-16.txt) | [#2192](https://github.com/sis-inf/ChuspaPulse/issues/2192) |
