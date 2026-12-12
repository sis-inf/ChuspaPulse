# Informe de ejecución: alertas por umbral e historial

## 1. Datos generales

| Campo | Valor |
|---|---|
| Proyecto | ChuspaPulse |
| Issue | #2150 |
| Rama | `test/ejecucion-alertas-umbrales-e-historial` |
| Commit probado | `fc57be4` |
| Entorno | GitHub Codespaces, Linux |
| Ejecutable | `build/bin/chuspapulse` |
| Base de datos | SQLite |
| Cliente HTTP | curl 8.5.0 |
| SQLite | 3.53.4 |
| Compilador | g++ 13.3.0 |
| CMake | 3.28.3 |

## 2. Objetivo

Documentar la ejecución de las pruebas funcionales de alertas por umbral, consulta de alertas activas, persistencia del historial, paginación, validación de parámetros y comportamiento ante configuraciones inválidas.

Se utilizó el plan existente:

`tests/casos/funcionales/alertas-umbrales-e-historial.md`

El plan original no fue modificado.

## 3. Resumen de resultados

| Resultado | Cantidad |
|---|---:|
| Casos aprobados | 13 |
| Casos fallidos | 0 |
| Casos bloqueados | 0 |
| Total | 13 |

## 4. Detalle de ejecución

| ID | Prueba | Resultado observado | Estado | Evidencia |
|---|---|---|---|---|
| PULSE-ALRT-01 | Sin alertas activas | `/alerts` devolvió HTTP 200 con `{"alerts":[]}`. El historial y SQLite no contenían registros. | Pasa | `PULSE-ALRT-01-*` |
| PULSE-ALRT-02 | Disparo de alertas por umbral | Se generaron alertas de RAM, disco y CPU. Se insertaron tres registros en SQLite. | Pasa | `PULSE-ALRT-02.log` |
| PULSE-ALRT-03 | Consulta de alertas activas | `/alerts` devolvió HTTP 200, JSON con tres alertas, identificadores lógicos y marcas de tiempo UTC. | Pasa | `PULSE-ALRT-03.txt` |
| PULSE-ALRT-04 | Consulta del historial | `/alerts/history` devolvió los registros ordenados del más reciente al más antiguo. Se verificaron los datos en SQLite. | Pasa | `PULSE-ALRT-04-http.txt`, `PULSE-ALRT-04-sqlite.txt` |
| PULSE-ALRT-05 | Ausencia de duplicados durante 15 segundos | El número de registros permaneció en tres y no aparecieron nuevas advertencias de activación durante el intervalo. | Pasa | `PULSE-ALRT-05-history.txt` |
| PULSE-ALRT-06 | Activación y resolución de alerta CPU | La carga provocó la alerta CPU; al detenerla, la alerta dejó de estar activa. El historial conservó el registro y el log indicó su resolución. | Pasa | `PULSE-ALRT-06.log`, `PULSE-ALRT-06-resultados.txt` |
| PULSE-ALRT-07 | Persistencia después del reinicio | Al reiniciar con la misma base de datos se registraron nuevas transiciones. SQLite pasó de tres a seis registros. | Pasa | `PULSE-ALRT-07-primer-arranque.log`, `PULSE-ALRT-07-segundo-arranque.log`, `PULSE-ALRT-07-resultados.txt` |
| PULSE-ALRT-08 | Paginación del historial | Las consultas con `limite=1`, `limite=1&offset=1`, `limite=1000` y `offset=10` devolvieron HTTP 200 y resultados coherentes. | Pasa | `PULSE-ALRT-08-resultados.txt`, `PULSE-ALRT-08-complemento.txt` |
| PULSE-ALRT-09 | Límites inválidos de paginación | `limite=0`, `limite=1001` y `limite=abc` devolvieron HTTP 400 con el mensaje de validación esperado. | Pasa | `PULSE-ALRT-09-resultados.txt`, `PULSE-ALRT-09-complemento.txt` |
| PULSE-ALRT-10 | Offset negativo | `offset=-1` devolvió HTTP 400 con el mensaje de validación esperado. | Pasa | `PULSE-ALRT-10-resultados.txt` |
| PULSE-ALRT-11 | Parámetros repetidos y no soportados | `limite=2&limite=2` y `desde=0` devolvieron HTTP 400 con los mensajes correspondientes. | Pasa | `PULSE-ALRT-11-resultados.txt`, `PULSE-ALRT-11-complemento.txt` |
| PULSE-ALRT-12 | Validación de método y parámetros en `/alerts` | `GET /alerts` con parámetros devolvió HTTP 400; `POST /alerts` devolvió HTTP 404. | Pasa | `PULSE-ALRT-12-resultados.txt` |
| PULSE-ALRT-13 | Configuración inválida | `cpu_max=150` impidió el arranque con código 1 y el mensaje esperado. Con el agente detenido, la consulta HTTP devolvió código 000. | Pasa | `PULSE-ALRT-13.log`, `PULSE-ALRT-13-conexion.txt` |

## 5. Observaciones

- En el caso PULSE-ALRT-07 se comprobó que el historial persiste entre reinicios y que las nuevas activaciones generan registros adicionales.
- Durante el complemento de PULSE-ALRT-08 se reinició el agente con la configuración de umbrales bajos. Esto produjo tres registros adicionales, por lo que el historial pasó de seis a nueve registros. La consulta `limite=1000` devolvió los nueve registros y `offset=10` devolvió un arreglo vacío.
- Los identificadores de `/alerts` representan los tipos lógicos de alerta; los identificadores de `/alerts/history` corresponden a las filas autoincrementales de SQLite.
- En PULSE-ALRT-11 también se probaron previamente variantes equivalentes de parámetros repetidos y no soportados. El complemento verificó las entradas exactas del plan.
- En PULSE-ALRT-13 se confirmó que el servicio no acepta conexiones después de detener el agente.
- No se identificaron fallos funcionales durante la ejecución.

## 6. Ubicación de evidencias

Las evidencias de terminal, respuestas HTTP, registros y consultas SQLite se encuentran en:

`tests/manuales/evidencias/alertas-umbrales-e-historial/`

## 7. Conclusión

Los 13 casos del plan funcional fueron ejecutados y aprobados. Se verificaron la activación y resolución de alertas, la consulta de alertas activas, la persistencia del historial, la paginación, la validación de parámetros y el rechazo de configuraciones inválidas.

No se registraron defectos funcionales confirmados durante esta ejecución.
