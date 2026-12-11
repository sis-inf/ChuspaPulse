# Informe de ejecución de pruebas manuales: formateadores JSON, CSV y texto plano

## 1. Información general

- Issue relacionado: #2123.
- Fecha de ejecución: 11/12/2026.
- Plan: `tests/casos/funcionales/formateadores-json-csv-texto.md`.
- Autora del plan: magalylucas-beep.
- Ejecutor: condoriamith11-cmd.
- Rama: `test/ejecucion-formateadores-json-csv-texto`.
- Commit probado: `b7cded0227937b0dbdd900c733926751b78a8033`.

## 2. Entorno de ejecución

| Componente | Versión |
|---|---|
| Sistema operativo | Linux Mint 22.3 |
| Kernel | 7.0.0-34-generic |
| Compilador GNU g++ | 13.3.0 |
| CMake | 3.28.3 |
| jq | 1.7 |
| Python | 3.12.3 |
| SQLite | 3.45.1 |
| curl | 8.5.0 |
| ChuspaPulse | 0.1.0 |
| Configuración regional adicional | es_ES.UTF-8 |

## 3. Preparación del entorno

Se actualizó el repositorio desde la rama dev y se creó una rama independiente para ejecutar las pruebas.

Se compiló el proyecto mediante:

```bash
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build -j2
```

La compilación finalizó correctamente y generó el ejecutable de 2,6 MB en `./build/bin/chuspapulse`.

Se utilizó esta ruta en lugar de `./build/chuspapulse`, indicada inicialmente en el plan.

Las evidencias fueron registradas mediante salidas reales de terminal, utilizando `tee`.

## 4. Registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-FMT1-01 | JSON sintácticamente válido. CLI, jq y json.tool finalizaron con código 0. | Pasa | PULSE-FMT1-01.txt | — |
| PULSE-FMT1-02 | Se obtuvieron 18 métricas con los campos nombre, valor, unidad y timestamp. Timestamp entero y validaciones exitosas. | Pasa | PULSE-FMT1-02.txt | — |
| PULSE-FMT1-03 | Cabecera CSV exacta y dos líneas: cabecera y fila de datos. | Pasa | PULSE-FMT1-03.txt | — |
| PULSE-FMT1-04 | Ambas líneas contienen ocho columnas. La fila cumple el patrón de timestamp entero y siete valores con dos decimales. | Pasa | PULSE-FMT1-04.txt | — |
| PULSE-FMT1-05 | Salida de cinco líneas, fecha ISO 8601 UTC y etiquetas CPU, RAM, Disco y Red. Ninguna línea alcanza 80 caracteres. | Pasa | PULSE-FMT1-05.txt | — |
| PULSE-FMT1-06 | JSON y CSV muestran el epoch 1797000169, equivalente a 2026-12-11T14:42:49Z. Diferencia máxima de 0 segundos. | Pasa | PULSE-FMT1-06.txt | — |
| PULSE-FMT1-07 | CPU de 0.0 en los tres formatos. RAM usada de 4836.12 MB y total de 7824.58 MB. Texto de 4.7 GB/7.6 GB. Valores dentro de las tolerancias establecidas. | Pasa | PULSE-FMT1-07.txt | — |
| PULSE-FMT1-08 | JSON sin métricas de RAM ni disco. CSV con ceros en sus columnas correspondientes y texto con 0.0 B/0.0 B. Se conservan otros colectores activos. | Pasa | PULSE-FMT1-08.txt | — |
| PULSE-FMT1-09 | JSON sin cpu.usage. CSV con cpu_pct de 0.00 y valores reales de RAM y disco. Texto con CPU de 0.0 %. | Pasa | PULSE-FMT1-09.txt | — |
| PULSE-FMT1-10 | Las pruebas específicas de snapshots e historiales vacíos pasaron en los tres formateadores. CTest: 450 pruebas exitosas, código 0. | Pasa | PULSE-FMT1-10.txt y PULSE-FMT1-10-ctest.txt | — |
| PULSE-FMT1-11 | XML rechazado con el mensaje de formato no soportado y lista de formatos válidos. Código 1 y stdout de 0 bytes. | Pasa | PULSE-FMT1-11.txt | — |
| PULSE-FMT1-12 | Se muestra Error: falta valor para --format. Código de salida 1. | Pasa | PULSE-FMT1-12.txt | — |
| PULSE-FMT1-13 | JSON, Csv y texto fueron rechazados con el mensaje correspondiente y código 1 en los tres casos. | Pasa | PULSE-FMT1-13.txt | — |
| PULSE-FMT1-14 | Con locale es_ES.UTF-8 y separador regional de coma, CSV conserva ocho columnas, punto decimal y dos decimales. Validación con grep exitosa. | Pasa | PULSE-FMT1-14.txt | — |

## 5. Observaciones

### PULSE-FMT1-07: consistencia de valores y unidades

| Métrica | JSON convertido a MB | CSV en MB | Diferencia |
|---|---:|---:|---:|
| RAM utilizada | 4836.12 | 4836.12 | 0.0001 % |
| RAM total | 7824.58 | 7824.58 | 0.0 % |

La diferencia máxima de CPU entre los tres formatos fue de 0 puntos porcentuales.

El formato texto mostró 4.7 GB de RAM utilizada y 7.6 GB de RAM total, valores coherentes con la conversión y el redondeo aplicado.

### PULSE-FMT1-08 y PULSE-FMT1-09: snapshots parciales

El parámetro --metrics controla los colectores de CPU, RAM y disco.

Durante las pruebas se observaron métricas adicionales de red, procesos, carga del sistema, uptime y temperatura.

Se revisó `src/collectors/collector_registry.cpp` en el commit probado y se comprobó que dichos colectores se registran independientemente de los flags correspondientes a CPU, RAM y disco.

Los formatos mantienen su estructura y representan con ceros las métricas ausentes. No se confirmó un defecto funcional en los formateadores.

### PULSE-FMT1-10: snapshots e historiales vacíos

Se verificó la ejecución satisfactoria de las siguientes pruebas existentes:

| Prueba | Resultado |
|---|---|
| TestFormatterJSON.Test_SnapshotVacio | Pasa |
| TestFormatterJSON.Test_HistorialVacio | Pasa |
| TestFormatterCSV.Test_SnapshotVacioUsaCeros | Pasa |
| TestFormatterCSV.Test_HistorialVacioSoloCabecera | Pasa |
| TestFormatterText.Test_SnapshotVacioUsaCeros | Pasa |
| TestFormatterText.Test_HistorialVacioDevuelveStringVacio | Pasa |

Resultados generales de CTest:

- Pruebas ejecutadas: 450.
- Pruebas satisfactorias: 450.
- Pruebas fallidas: 0.
- Tiempo total: 2.42 segundos.
- Código de salida: 0.

### Disponibilidad de batería

Durante las ejecuciones apareció una advertencia indicando que no se encontraba la fuente de batería BAT0.

Esta condición no impidió la recolección de las demás métricas ni la generación de los formatos solicitados.

### Advertencias de compilación

Se observaron advertencias relacionadas con dependencias externas y el valor de retorno de json::parse en una prueba existente. La compilación finalizó correctamente.

## 6. Resumen de resultados

| Indicador | Cantidad |
|---|---:|
| Casos planificados | 14 |
| Casos ejecutados | 14 |
| Casos que pasan | 14 |
| Casos que fallan | 0 |
| Casos bloqueados | 0 |
| Bugs funcionales confirmados | 0 |
| Cumplimiento del plan | 100 % |

## 7. Evidencias

Las evidencias se encuentran en:

`tests/manuales/evidencias/formateadores-json-csv-texto/`

Se incluyen los registros de los 14 casos, el entorno de ejecución y el registro completo de CTest.

## 8. Conclusión

Los formateadores JSON, CSV y texto plano cumplen los criterios verificables del plan de pruebas manuales.

Se comprobó la validez sintáctica, la estructura de los formatos, la consistencia de timestamps y unidades, el tratamiento de métricas ausentes, los snapshots e historiales vacíos y la validación de argumentos incorrectos.

No se confirmaron bugs funcionales durante la ejecución de los casos planificados. Por tanto, no fue necesario abrir issues de tipo bug.

No se modificó el código funcional ni el plan de pruebas.