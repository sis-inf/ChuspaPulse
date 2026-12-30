# Ejecución de CPU, memoria y disco

9 casos pasaron y 3 fallaron de los 12 ejecutados.

## Entorno

- 26 de diciembre de 2026 · Linux Mint 22.3 x86_64 · Linux 6.14.0-37-generic
- ChuspaPulse 0.1.0 · dev · d73ccdbff7d90b62d4c52296a254bf6521a76529
- CMake 3.28.3, g++ 13.3.0, curl 8.5.0, SQLite 3.45.1, mawk 1.3.4, ss 6.1.0, procps-ng 4.0.4 (free, ps y top), mpstat 12.6.1 y coreutils 9.4 (df, dd, yes y nproc).
- [Plan y funciones auxiliares](../casos/funcionales/colectores-cpu-memoria-disco.md). Se compiló con CMake en /tmp/bpulse26. BIN apunta a bin/chuspapulse dentro de esa carpeta. BASE usa 127.0.0.1 y el puerto 18080. arrancar y detener corresponden a A y D, con intervalo de 1000 ms y cinco segundos de arranque.
- La carga usó un proceso yes por cada uno de los 16 núcleos lógicos. Se detuvieron solo los procesos de la prueba.

Las expectativas de memoria de los casos 01 y 10 difieren de las métricas actuales. El antecedente [#2172](https://github.com/sis-inf/ChuspaPulse/issues/2172) corresponde a otro plan. La prueba de recuperación se repitió sin carga concurrente.

## Registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-COL1-01 | El JSON añade memory.total y memory.available a las seis métricas previstas. Las unidades coinciden. | Falla | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-01.txt) | [#2194](https://github.com/sis-inf/ChuspaPulse/issues/2194) |
| PULSE-COL1-02 | 16 núcleos según JSON, /proc/stat y ambas variantes de nproc. | Pasa | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-02.txt) | — |
| PULSE-COL1-03 | JSON 0 %, mpstat 1,59 % y top 2,3 %. Diferencia inferior a 15 puntos. | Pasa | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-03.txt) | — |
| PULSE-COL1-04 | Con los 16 núcleos ocupados, --once dio 0 % frente al 100 % de mpstat. | Falla | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-04.txt) | [#2195](https://github.com/sis-inf/ChuspaPulse/issues/2195) |
| PULSE-COL1-05 | Diferencia de 331 776 bytes respecto de free, dentro del 2 %. | Pasa | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-05.txt) | — |
| PULSE-COL1-06 | Las cuatro comparaciones con df cumplen el margen del 0,5 %. | Pasa | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-06.txt) | — |
| PULSE-COL1-07 | 20 muestras válidas de 20. | Pasa | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-07.txt) | — |
| PULSE-COL1-08 | En ejecución aislada, CPU de 8,21 % a 100 % y vuelta a 1,72 %. mpstat dio 100 %. | Pasa | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-08.txt) | — |
| PULSE-COL1-09 | Tres métricas de disco. El total coincide con la raíz, 250 375 106 560 bytes. | Pasa | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-09.txt) | — |
| PULSE-COL1-10 | ram devuelve tres métricas de memoria en lugar de una. cpu,disk devuelve las cinco esperadas. | Falla | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-10.txt) | [#2194](https://github.com/sis-inf/ChuspaPulse/issues/2194) |
| PULSE-COL1-11 | Cuatro listas inválidas rechazadas con código 1 y sin métricas. | Pasa | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-11.txt) | — |
| PULSE-COL1-12 | xml, JSON y la opción sin valor terminaron con código 1 y diagnóstico específico. | Pasa | [Salida](../manuales/evidencias/colectores-cpu-memoria-disco/PULSE-COL1-12.txt) | — |
