# Ejecución de red, uptime y carga media

De 15 casos, 8 pasaron, 6 fallaron y 1 quedó bloqueado.

## Entorno

- 26 de diciembre de 2026 · Linux Mint 22.3 x86_64 · Linux 6.14.0-37-generic
- ChuspaPulse 0.1.0 · dev · d73ccdbff7d90b62d4c52296a254bf6521a76529
- CMake 3.28.3, g++ 13.3.0, curl 8.5.0, SQLite 3.45.1, mawk 1.3.4, ss 6.1.0, procps-ng 4.0.4 (free, ps y top), mpstat 12.6.1 y coreutils 9.4 (df, dd, yes y nproc).
- [Plan y funciones auxiliares](../casos/funcionales/colectores-red-uptime-loadavg.md). Se compiló con CMake en /tmp/bpulse26. BIN apunta a bin/chuspapulse dentro de esa carpeta. BASE usa 127.0.0.1 y el puerto 18081. arrancar y detener corresponden a A y D, con intervalo de 1000 ms y cinco segundos de arranque.
- Se usaron espacios de nombres privados de usuario, montaje y red con unshare. La función falso usa unshare -Urm en lugar de sudo unshare -m.

Los casos 06 a 10 se calificaron con las claves del plan. La segunda medición usa network.rx_bytes y network.tx_bytes. El cálculo con campos vacíos no demuestra que los contadores sean válidos.

## Registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-COL2-01 | 467 s frente a 467,66 s en /proc/uptime. | Pasa | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-01.txt) | — |
| PULSE-COL2-02 | Una entrada en segundos con valor entero 467. | Pasa | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-02.txt) | — |
| PULSE-COL2-03 | Avance de 467 a 472 s. | Pasa | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-03.txt) | — |
| PULSE-COL2-04 | Los tres promedios coinciden con /proc/loadavg dentro de las tolerancias. | Pasa | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-04.txt) | — |
| PULSE-COL2-05 | Los tres valores cumplen el redondeo a centésimas. | Pasa | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-05.txt) | — |
| PULSE-COL2-06 | Faltan net.rx y net.tx. Con network.rx_bytes y network.tx_bytes se obtienen seis valores válidos. | Falla | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-06.txt) | [#2193](https://github.com/sis-inf/ChuspaPulse/issues/2193) |
| PULSE-COL2-07 | Los nombres del plan no existen. Los contadores actuales coinciden con /proc/net/dev en bytes. | Falla | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-07.txt) | [#2193](https://github.com/sis-inf/ChuspaPulse/issues/2193) |
| PULSE-COL2-08 | Sin valores con los nombres del plan. Con los actuales, RX aumentó 141 185 bytes y TX 67 524 para 11 540 bytes descargados. | Falla | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-08.txt) | [#2193](https://github.com/sis-inf/ChuspaPulse/issues/2193) |
| PULSE-COL2-09 | El cálculo original tomó datos vacíos por cero. Con los nombres actuales, RX aumentó 27 787 bytes y lo 456 073. | Falla | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-09.txt) | [#2193](https://github.com/sis-inf/ChuspaPulse/issues/2193) |
| PULSE-COL2-10 | El control original acepta cinco pares vacíos. Con los nombres actuales hay cinco pares no decrecientes. | Falla | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-10.txt) | [#2193](https://github.com/sis-inf/ChuspaPulse/issues/2193) |
| PULSE-COL2-11 | El promedio de un minuto pasó de 6,95 a 14,18 y coincidió con /proc/loadavg. | Pasa | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-11.txt) | — |
| PULSE-COL2-12 | Tres entradas inválidas devuelven 0 s, aviso y salida 0. | Pasa | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-12.txt) | — |
| PULSE-COL2-13 | Las tres entradas terminan con código 134 y sin uptime. El error se origina en proc_collector. | Falla | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-13.txt) | [#2176](https://github.com/sis-inf/ChuspaPulse/issues/2176) |
| PULSE-COL2-14 | El montaje no sustituyó los contadores reales. No apareció el diagnóstico del dato inválido. | Bloqueado | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-14.txt) | — |
| PULSE-COL2-15 | Solo lo en el espacio de red aislado. Ambos contadores actuales valen cero y el proceso sale con 0. | Pasa | [Salida](../manuales/evidencias/colectores-red-uptime-loadavg/PULSE-COL2-15.txt) | — |
