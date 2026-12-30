# Escenarios de Chaos Testing para el agente ChuspaPulse

## 1. Objetivo

Este documento define escenarios controlados de Chaos Testing para evaluar la resiliencia del agente ChuspaPulse frente a fallos de almacenamiento, configuración, señales del sistema operativo, recursos del contenedor y conexiones HTTP.

Los experimentos permiten comprobar que el agente puede detectar errores, mantener un comportamiento seguro, recuperarse cuando desaparece la condición de fallo y conservar la integridad de sus datos.

Los escenarios están diseñados para ejecutarse en un entorno de pruebas aislado. No deben realizarse directamente sobre instalaciones de producción.

## 2. Alcance

Se contemplan los siguientes escenarios:

| ID | Escenario | Componente afectado |
|---|---|---|
| CT-01 | Sistema de archivos `/data` lleno | Almacenamiento |
| CT-02 | Sistema de archivos `/data` en solo lectura | Almacenamiento |
| CT-03 | Eliminación de `pulso.toml` antes de SIGHUP | Configuración |
| CT-04 | SIGKILL durante una escritura SQLite | Persistencia |
| CT-05 | Ráfaga de 10 señales SIGHUP | Recarga de configuración |
| CT-06 | Ausencia de `/sys/class/thermal` | Collector térmico |
| CT-07 | Saturación de conexiones HTTP | Servidor HTTP |
| CT-08 | Bloqueo temporal de SQLite | Base de datos |

## 3. Requisitos del entorno

Antes de ejecutar los escenarios se necesita:

- Una máquina Linux o un contenedor desechable.
- Una compilación funcional del agente ChuspaPulse.
- Docker, si se utiliza aislamiento mediante contenedores.
- SQLite3 para verificar la integridad de la base de datos.
- `curl` para consultar los endpoints HTTP.
- Permisos suficientes para configurar los recursos temporales del entorno.
- Una base de datos y un archivo de configuración exclusivos para pruebas.

Definir las siguientes variables de ejemplo, adaptándolas al entorno:

```bash
export CHAOS_DIR="/tmp/chusp pulse-chaos"
export DB_PATH="$CHAOS_DIR/data/pulso.db"
export CONFIG_PATH="$CHAOS_DIR/pulso.toml"
export BASE_URL="http://127.0.0.1:8080"
```

Para evitar problemas con espacios en las rutas, se recomienda utilizar una ruta sin espacios:

```bash
export CHAOS_DIR="/tmp/chuspulse-chaos"
export DB_PATH="$CHAOS_DIR/data/pulso.db"
export CONFIG_PATH="$CHAOS_DIR/pulso.toml"
export BASE_URL="http://127.0.0.1:8080"
```

Crear el directorio de pruebas:

```bash
mkdir -p "$CHAOS_DIR/data"
```

El agente debe iniciarse utilizando exclusivamente esta configuración y almacenamiento temporal.

## 4. Validaciones comunes

Después de cada escenario se deben realizar las siguientes comprobaciones.

### 4.1 Integridad de SQLite

Ejecutar:

```bash
sqlite3 "$DB_PATH" "PRAGMA integrity_check;"
```

Resultado esperado:

```text
ok
```

Si la base de datos no existe porque el escenario impidió su creación, debe registrarse como una condición de fallo y no interpretarse como una validación satisfactoria.

### 4.2 Estado del agente

Consultar el endpoint de readiness:

```bash
curl -i "$BASE_URL/ready"
```

Resultado esperado después de la recuperación:

- El agente vuelve a responder.
- El endpoint indica que está preparado.
- No existen errores persistentes que impidan su funcionamiento.

Durante una inyección de fallos, el estado puede cambiar dependiendo de la gravedad del problema.

### 4.3 Registros

Revisar los registros del agente para identificar:

- Errores de escritura.
- Fallos de apertura de archivos.
- Errores de recarga de configuración.
- Señales recibidas.
- Fallos de conexión.
- Recuperaciones y reinicios.

## 5. Escenarios de Chaos Testing

### CT-01. Sistema de archivos `/data` lleno

**Objetivo:** comprobar el comportamiento del agente cuando no dispone de espacio para almacenar nuevos registros.

**Inyección del fallo:**

Utilizar un volumen temporal y limitado dentro de un contenedor de pruebas.

Ejemplo de configuración Docker:

```bash
docker run --rm -it \
  --tmpfs /data:rw,size=16m \
  --name chuspulse-chaos \
  imagen-pruebas
```

Dentro del entorno, generar archivos temporales hasta agotar el espacio disponible. No utilizar el disco real del sistema para esta prueba.

**Resultado esperado:**

- El agente detecta el error de escritura.
- No termina inesperadamente.
- Registra el problema de almacenamiento.
- No declara exitosas operaciones que no se pudieron persistir.
- Mantiene un comportamiento controlado mientras no exista espacio.

**Recuperación:**

Eliminar los archivos temporales de prueba y comprobar que el agente puede volver a escribir.

**Verificación:**

- Consultar los registros.
- Ejecutar `PRAGMA integrity_check`.
- Consultar `/ready` después de recuperar el espacio.

### CT-02. Sistema de archivos `/data` en modo solo lectura

**Objetivo:** comprobar que el agente maneja correctamente los errores de escritura cuando el almacenamiento no permite modificaciones.

**Inyección del fallo:**

Montar el volumen de datos de un contenedor de pruebas como solo lectura.

Ejemplo:

```bash
docker run --rm -it \
  --mount type=bind,source=/tmp/chuspulse-chaos/data,target=/data,readonly \
  imagen-pruebas
```

El contenedor debe utilizar exclusivamente datos desechables.

**Resultado esperado:**

- El agente detecta que no puede escribir.
- Registra el error correspondiente.
- No corrompe deliberadamente los datos existentes.
- Evita entrar en un ciclo de reinicios por errores de escritura.

**Recuperación:**

Detener el contenedor y volver a montarlo con permisos de escritura.

**Verificación:**

- Confirmar que el volumen vuelve a permitir escrituras.
- Ejecutar `PRAGMA integrity_check`.
- Comprobar el endpoint `/ready`.

### CT-03. Eliminación de `pulso.toml` antes de enviar SIGHUP

**Objetivo:** comprobar que el agente maneja una recarga de configuración cuando el archivo de configuración ha desaparecido.

**Inyección del fallo:**

1. Iniciar el agente con una copia temporal de `pulso.toml`.
2. Confirmar que se encuentra funcionando.
3. Eliminar únicamente la copia temporal.
4. Enviar SIGHUP al proceso de pruebas.

Ejemplo:

```bash
rm "$CONFIG_PATH"
kill -HUP "$AGENT_PID"
```

`AGENT_PID` debe corresponder exclusivamente al proceso iniciado para el experimento.

**Resultado esperado:**

- El agente registra que no puede leer el archivo.
- No termina inesperadamente.
- No sustituye silenciosamente una configuración válida por valores incompletos.
- Mantiene la última configuración válida si esa es la política implementada.

**Recuperación:**

Restaurar el archivo de configuración temporal y enviar nuevamente SIGHUP.

```bash
cp pulso.toml.backup "$CONFIG_PATH"
kill -HUP "$AGENT_PID"
```

**Verificación:**

- Comprobar los registros de recarga.
- Ejecutar `PRAGMA integrity_check`.
- Consultar `/ready`.

### CT-04. SIGKILL durante una escritura SQLite

**Objetivo:** evaluar la recuperación de SQLite cuando el proceso del agente termina abruptamente durante una operación de escritura.

**Inyección del fallo:**

1. Utilizar una base SQLite temporal.
2. Preparar una operación de escritura repetitiva mediante el mecanismo de pruebas del proyecto.
3. Identificar el instante de escritura mediante registros o instrumentación.
4. En ese instante, enviar SIGKILL exclusivamente al proceso de pruebas.

```bash
kill -KILL "$AGENT_PID"
```

No utilizar este comando sobre procesos de producción ni sobre procesos ajenos al experimento.

**Resultado esperado:**

- El proceso termina inmediatamente.
- SQLite conserva la integridad de las transacciones confirmadas.
- Las transacciones incompletas se revierten o recuperan mediante sus mecanismos de journaling.
- El agente puede iniciarse nuevamente sin requerir la eliminación de la base de datos.

**Recuperación:**

Iniciar nuevamente el agente utilizando la misma base de datos temporal.

**Verificación:**

```bash
sqlite3 "$DB_PATH" "PRAGMA integrity_check;"
```

Resultado esperado:

```text
ok
```

Consultar también `/ready` después del reinicio.

### CT-05. Ráfaga de 10 señales SIGHUP

**Objetivo:** comprobar la estabilidad del mecanismo de recarga de configuración ante múltiples señales consecutivas.

**Inyección del fallo:**

Con el agente de pruebas en ejecución, enviar diez señales SIGHUP:

```bash
for i in $(seq 1 10); do
    kill -HUP "$AGENT_PID"
done
```

**Resultado esperado:**

- El agente procesa las señales sin terminar inesperadamente.
- No aparecen errores de concurrencia ni corrupción de configuración.
- Las recargas no provocan bloqueos permanentes.
- La configuración final permanece consistente.

Si la implementación agrupa señales consecutivas, debe documentarse ese comportamiento.

**Recuperación:**

No se requiere una recuperación especial si el agente continúa funcionando. Si se detecta un estado inconsistente, reiniciar el proceso de pruebas con una configuración válida.

**Verificación:**

- Revisar los registros de recarga.
- Comprobar la configuración activa.
- Ejecutar `PRAGMA integrity_check`.
- Consultar `/ready`.

### CT-06. Ausencia de `/sys/class/thermal`

**Objetivo:** verificar que el agente puede funcionar en contenedores o sistemas que no exponen información térmica.

**Inyección del fallo:**

Ejecutar el agente en un contenedor aislado que no tenga acceso al sistema de archivos de sensores térmicos.

No modificar ni eliminar directorios del sistema anfitrión.

**Resultado esperado:**

- El collector térmico detecta la ausencia de información.
- El agente no termina inesperadamente.
- Los demás collectors continúan funcionando.
- La ausencia de sensores se registra como una limitación del entorno.

**Recuperación:**

No requiere intervención si el entorno no dispone de sensores. Si posteriormente se proporciona acceso a la información térmica, verificar que el collector pueda recuperarse según su implementación.

**Verificación:**

- Revisar los registros.
- Confirmar que las métricas no térmicas siguen disponibles.
- Ejecutar `PRAGMA integrity_check`.
- Consultar `/ready`.

### CT-07. Saturación de conexiones HTTP

**Objetivo:** comprobar la respuesta del servidor HTTP ante una cantidad elevada de conexiones concurrentes.

**Inyección del fallo:**

Ejecutar una carga controlada contra el servidor de pruebas.

Ejemplo utilizando ApacheBench:

```bash
ab -n 500 -c 50 "$BASE_URL/ready"
```

Los valores deben ajustarse a la capacidad del entorno de pruebas.

La prueba debe limitarse a localhost o a una red aislada.

**Resultado esperado:**

- El servidor mantiene un comportamiento controlado.
- Las conexiones rechazadas o expiradas no provocan la caída del agente.
- Las solicitudes válidas vuelven a procesarse cuando disminuye la carga.
- No se producen bloqueos permanentes.

**Recuperación:**

Finalizar la generación de carga y esperar a que disminuya la cantidad de conexiones activas.

**Verificación:**

- Consultar nuevamente `/ready`.
- Revisar los registros HTTP.
- Ejecutar `PRAGMA integrity_check`.
- Comprobar que el agente responde a solicitudes normales.

### CT-08. Bloqueo temporal de SQLite

**Objetivo:** comprobar que el agente maneja correctamente una base de datos bloqueada por otra conexión.

**Inyección del fallo:**

Abrir una conexión externa a la base de datos temporal y mantener una transacción de escritura sin confirmarla.

Ejemplo:

```bash
sqlite3 "$DB_PATH"
```

Dentro de SQLite:

```sql
BEGIN EXCLUSIVE;
```

Mantener la sesión abierta durante un período corto y observar el comportamiento del agente.

La prueba debe realizarse sobre una base de datos exclusiva del entorno de Chaos Testing.

**Resultado esperado:**

- El agente detecta el bloqueo o el timeout.
- No termina inesperadamente.
- Registra el error de acceso a la base de datos.
- No confirma operaciones que no pudo completar.

**Recuperación:**

Finalizar la transacción de prueba:

```sql
ROLLBACK;
```

Cerrar la conexión externa y comprobar que el agente puede volver a operar.

**Verificación:**

- Ejecutar `PRAGMA integrity_check`.
- Comprobar que SQLite permite nuevas operaciones.
- Consultar `/ready`.

## 6. Matriz de resultados esperados

| Escenario | El agente debe mantenerse estable | Recuperación posible | Integridad SQLite |
|---|---|---|---|
| CT-01: Disco lleno | Sí, con errores controlados | Sí | Verificar |
| CT-02: Solo lectura | Sí, con errores controlados | Sí | Verificar |
| CT-03: Configuración eliminada | Sí, si conserva configuración válida | Sí | Verificar |
| CT-04: SIGKILL durante escritura | No, el proceso termina deliberadamente | Sí, mediante reinicio | Obligatoria |
| CT-05: Diez SIGHUP | Sí | Sí | Verificar |
| CT-06: Sin sensores térmicos | Sí | No requiere intervención | Verificar |
| CT-07: Saturación HTTP | Sí, con degradación controlada | Sí | Verificar |
| CT-08: SQLite bloqueado | Sí, con errores controlados | Sí | Obligatoria |

## 7. Criterios de aceptación

Un escenario se considera satisfactorio cuando:

1. La falla puede reproducirse de manera controlada.
2. El agente responde de acuerdo con el comportamiento esperado.
3. Los errores quedan registrados de manera comprensible.
4. No se produce corrupción de datos confirmados.
5. La condición de fallo puede retirarse sin dejar el entorno inutilizable.
6. El agente recupera su funcionamiento normal.
7. La comprobación de integridad SQLite devuelve `ok` cuando existe una base de datos válida.
8. El endpoint `/ready` vuelve a indicar que el agente está preparado.

Una prueba que no pueda ejecutar su inyección o validación debe marcarse como inconclusa, no como satisfactoria.

## 8. Limpieza del entorno

La limpieza debe realizarse después de finalizar los experimentos.

### 8.1 Detener el agente de pruebas

Enviar una señal de terminación al proceso identificado para el experimento:

```bash
kill -TERM "$AGENT_PID"
```

Esperar a que termine antes de continuar.

### 8.2 Cerrar conexiones SQLite

Comprobar que no existan conexiones de prueba abiertas y que las transacciones pendientes hayan sido finalizadas.

### 8.3 Retirar recursos temporales

Detener los contenedores utilizados y retirar los volúmenes temporales creados exclusivamente para los experimentos.

### 8.4 Eliminar los datos temporales

Una vez confirmada la finalización de las pruebas y que la ruta corresponde al entorno aislado:

```bash
rm -rf -- "$CHAOS_DIR"
```

No ejecutar esta operación si `CHAOS_DIR` apunta a una ubicación compartida o a datos reales.

## 9. Registro de resultados

Para mantener trazabilidad, se recomienda registrar cada ejecución utilizando una tabla como la siguiente:

| Campo | Descripción |
|---|---|
| Identificador | Código del escenario |
| Fecha | Fecha de ejecución |
| Entorno | Sistema operativo y configuración |
| Inyección | Fallo aplicado |
| Resultado observado | Comportamiento real |
| Recuperación | Procedimiento realizado |
| SQLite | Resultado de integrity_check |
| Readiness | Estado de `/ready` |
| Estado final | PASS, FAIL o INCONCLUSO |
| Observaciones | Errores y detalles adicionales |

## 10. Conclusión

Los escenarios definidos permiten evaluar la resiliencia del agente ChuspaPulse ante condiciones anormales de almacenamiento, configuración, señales, sensores, conexiones HTTP y acceso a SQLite.

La ejecución debe realizarse progresivamente en entornos aislados, comenzando por fallos de bajo impacto y avanzando hacia pruebas de terminación abrupta.

Los resultados deben registrarse para identificar problemas, validar mecanismos de recuperación y mejorar la confiabilidad del agente antes de desplegar nuevas versiones en producción.