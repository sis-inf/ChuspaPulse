# Runbook SRE: diagnóstico y resolución de incidentes

## 1. Objetivo

Este documento establece procedimientos operativos para diagnosticar, mitigar y prevenir incidentes durante la ejecución de ChuspaPulse en entornos Linux y de producción.

Cada escenario incluye:

- **Síntoma:** comportamiento observable.
- **Diagnóstico:** comandos para identificar la causa.
- **Mitigación inmediata:** acciones para recuperar o reducir el impacto.
- **Prevención:** medidas para evitar que el incidente se repita.

Los comandos que utilizan `chuspapulse` deben adaptarse a la ruta real del ejecutable y a los argumentos utilizados durante el despliegue.

## 2. Clasificación de severidad

| Severidad | Descripción | Tiempo de atención recomendado | Ejemplo |
|---|---|---|---|
| SEV1 - Crítica | Interrupción completa del servicio o pérdida importante de datos. | Inmediata | El agente no inicia y no existe monitoreo alternativo. |
| SEV2 - Alta | Funcionalidad crítica degradada o métricas importantes ausentes. | Prioritaria | Storage inaccesible o ausencia de métricas esenciales. |
| SEV3 - Media | Degradación parcial con servicio disponible. | En horario de atención prioritaria | Un collector falla o el almacenamiento deja de actualizarse. |
| SEV4 - Baja | Problema menor sin impacto significativo en la operación. | Planificada | Configuración incorrecta de una métrica no crítica. |

La severidad definitiva debe considerar el impacto real, la cantidad de sistemas afectados, la duración y la disponibilidad de mecanismos alternativos de monitoreo.

## 3. Información inicial para cualquier incidente

Antes de intervenir:

1. Registrar la hora de detección y el entorno afectado.
2. Identificar la versión y los argumentos utilizados para iniciar ChuspaPulse.
3. Comprobar el estado del proceso y del servicio.
4. Revisar los registros antes de reiniciar o modificar archivos.
5. Evitar eliminar la base de datos o finalizar procesos sin identificar su función.

### Comandos iniciales

Consultar el estado del servicio:

```bash
sudo systemctl status ChuspaPulse
```

Consultar los últimos registros:

```bash
sudo journalctl -u ChuspaPulse -n 100 --no-pager
```

Seguir los registros en tiempo real:

```bash
sudo journalctl -u ChuspaPulse -f
```

Si la unidad instalada tiene otro nombre, sustituir `ChuspaPulse` por el nombre real del servicio.

Comprobar los procesos:

```bash
pgrep -a -f chuspapulse
```

Comprobar el espacio disponible:

```bash
df -h
```

## 4. Escenarios de incidentes

### 4.1. El endpoint `/ready` devuelve HTTP 503

**Severidad inicial:** SEV2 - Alta.

#### Síntoma

El endpoint de disponibilidad responde con HTTP 503 y un estado `not_ready`.

Esto indica que al menos una de las comprobaciones de disponibilidad no se completó correctamente.

ChuspaPulse verifica:

- **Storage:** ejecuta una consulta mediante `storage.total()`.
- **Sampler:** comprueba que el proceso de muestreo esté en ejecución.

#### Diagnóstico

Consultar el endpoint:

```bash
curl -i http://localhost:8080/ready
```

Consultar el estado general:

```bash
curl -i http://localhost:8080/health
```

Consultar los registros:

```bash
sudo journalctl -u ChuspaPulse -n 100 --no-pager
```

Buscar errores relacionados con almacenamiento y muestreo:

```bash
sudo journalctl -u ChuspaPulse --no-pager | grep -Ei 'storage|sampler|sqlite|error|exception'
```

Comprobar si el proceso está activo:

```bash
pgrep -a -f chuspapulse
```

Verificar que el puerto HTTP está escuchando:

```bash
ss -ltnp | grep ':8080'
```

#### Mitigación inmediata

Si el problema está relacionado con el proceso:

```bash
sudo systemctl restart ChuspaPulse
```

Comprobar nuevamente:

```bash
curl -i http://localhost:8080/ready
sudo systemctl status ChuspaPulse
```

Si el problema está relacionado con SQLite, seguir el procedimiento del escenario 4.3 antes de reiniciar repetidamente.

Si el sampler no está activo, revisar los registros para identificar por qué no se inició o por qué terminó.

#### Prevención

- Supervisar periódicamente `/ready`.
- Configurar alertas cuando la respuesta sea distinta de HTTP 200.
- Revisar los registros de Storage y Sampler.
- Comprobar el espacio disponible en disco.
- Verificar la disponibilidad de la base de datos durante el despliegue.

**Nota operativa:** un error al guardar un snapshot no significa necesariamente que `/ready` responda 503. El sampler captura excepciones de escritura y continúa su ejecución. Si la consulta de Storage sigue funcionando y el sampler continúa activo, la comprobación de disponibilidad puede seguir respondiendo correctamente.

### 4.2. El puerto HTTP está ocupado

**Severidad inicial:** SEV2 - Alta si impide iniciar el agente.

#### Síntoma

ChuspaPulse no puede iniciar correctamente el servidor HTTP porque otro proceso utiliza el puerto configurado.

El puerto predeterminado es `8080`.

#### Diagnóstico

Comprobar si el puerto está ocupado:

```bash
sudo ss -ltnp | grep ':8080'
```

Identificar el proceso:

```bash
sudo lsof -i :8080
```

Consultar los procesos relacionados:

```bash
ps aux | grep '[c]huspapulse'
```

Revisar los registros del servicio:

```bash
sudo journalctl -u ChuspaPulse -n 100 --no-pager
```

#### Mitigación inmediata

Identificar primero qué aplicación está utilizando el puerto.

Si pertenece a una instancia anterior de ChuspaPulse, comprobar su estado:

```bash
sudo systemctl status ChuspaPulse
```

Si se confirma que el proceso pertenece a un servicio que puede detenerse:

```bash
sudo systemctl stop ChuspaPulse
```

Si el puerto pertenece a otra aplicación legítima, no detenerla sin autorización. Se puede cambiar el puerto de ChuspaPulse mediante su configuración y reiniciar el servicio.

Después del cambio, verificar el puerto configurado:

```bash
sudo ss -ltnp
```

Comprobar el endpoint:

```bash
curl -i http://localhost:8080/ready
```

Sustituir `8080` por el nuevo puerto cuando corresponda.

#### Prevención

- Asignar un puerto exclusivo para ChuspaPulse.
- Comprobar la disponibilidad del puerto antes del despliegue.
- Evitar iniciar varias instancias sobre la misma configuración.
- Documentar los puertos utilizados por los servicios del servidor.
- Supervisar el estado del servicio después de cada actualización.

### 4.3. SQLite está bloqueado o el disco está lleno

**Severidad inicial:** SEV2 - Alta si afecta al almacenamiento; SEV3 - Media si existe degradación parcial.

#### Síntoma

Pueden presentarse los siguientes comportamientos:

- Errores al abrir la base de datos.
- Mensajes como `database is locked`.
- Errores de escritura.
- Mensajes como `database or disk is full`.
- El historial deja de actualizarse.

ChuspaPulse utiliza SQLite y activa el modo WAL durante la inicialización de Storage. El sampler captura las excepciones producidas al guardar snapshots y continúa el ciclo de ejecución.

#### Diagnóstico: comprobar espacio en disco

```bash
df -h
```

Comprobar el espacio disponible en el directorio de la base de datos:

```bash
df -h .
```

Identificar archivos grandes:

```bash
sudo du -sh /var/log/* 2>/dev/null
```

Localizar la base de datos:

```bash
find /var/lib /opt /home -name 'chuspapulse.db' 2>/dev/null
```

La ruta puede ser diferente según la configuración de `storage.ruta_db`.

#### Diagnóstico: comprobar bloqueos

Identificar procesos que utilizan la base de datos:

```bash
sudo lsof /ruta/a/chuspapulse.db
```

También se pueden revisar los archivos auxiliares del modo WAL:

```bash
ls -lh /ruta/a/chuspapulse.db*
```

Revisar los registros:

```bash
sudo journalctl -u ChuspaPulse -n 150 --no-pager | grep -Ei 'sqlite|locked|busy|disk|storage|error'
```

#### Diagnóstico: verificar integridad

Ejecutar:

```bash
sqlite3 /ruta/a/chuspapulse.db "PRAGMA integrity_check;"
```

El resultado esperado para una base de datos íntegra es:

```text
ok
```

#### Mitigación inmediata: disco lleno

1. Identificar qué directorios o archivos están consumiendo espacio.
2. Liberar espacio mediante procedimientos autorizados de mantenimiento.
3. No eliminar archivos de la base de datos ni sus archivos WAL/SHM mientras SQLite esté activo.
4. Comprobar nuevamente el espacio disponible.

```bash
df -h
```

Una vez recuperado el espacio, comprobar si las escrituras vuelven a funcionar.

#### Mitigación inmediata: base de datos bloqueada

1. Identificar qué proceso mantiene abierta la base de datos.
2. Determinar si se trata de otra instancia de ChuspaPulse o de un proceso de mantenimiento.
3. Detener de forma controlada el proceso que produce el conflicto, si corresponde.
4. Verificar nuevamente la base de datos.

Si es necesario detener el agente:

```bash
sudo systemctl stop ChuspaPulse
```

Después de confirmar que no hay procesos utilizando la base de datos, realizar una copia de seguridad:

```bash
cp /ruta/a/chuspapulse.db /ruta/a/chuspapulse.db.bak
```

Si la base de datos está dañada, conservar la copia original y solicitar una recuperación a partir de una copia de seguridad válida. No eliminar ni recrear la base de datos como primera medida.

#### Prevención

- Supervisar periódicamente el espacio disponible.
- Configurar una política de retención de datos.
- Mantener copias de seguridad periódicas.
- Evitar ejecutar varias instancias sobre la misma base de datos sin un diseño que contemple el acceso concurrente.
- Comprobar la integridad de SQLite durante las tareas de mantenimiento.
- Revisar los registros para detectar errores recurrentes de escritura.

### 4.4. La recarga de configuración mediante SIGHUP falla

**Severidad inicial:** SEV3 - Media.

#### Síntoma

Después de modificar el archivo TOML y enviar SIGHUP, la configuración no se recarga correctamente.

También puede ocurrir que el agente informe que la configuración fue recargada, pero algunos cambios no se reflejen en el comportamiento del servicio.

#### Diagnóstico

Identificar el PID del agente:

```bash
pgrep -a -f chuspapulse
```

Comprobar la configuración utilizada al iniciar:

```bash
ps aux | grep '[c]huspapulse'
```

Validar visualmente el archivo TOML:

```bash
cat /ruta/a/pulso.toml
```

Revisar los registros:

```bash
sudo journalctl -u ChuspaPulse -n 100 --no-pager | grep -Ei 'sighup|recarg|configuracion|error'
```

#### Mitigación inmediata

Enviar la señal al proceso correcto:

```bash
sudo kill -HUP PID
```

Sustituir `PID` por el identificador real del proceso.

También se puede utilizar systemd:

```bash
sudo systemctl kill -s HUP ChuspaPulse
```

Comprobar los registros después de enviar la señal:

```bash
sudo journalctl -u ChuspaPulse -n 50 --no-pager
```

Si aparece un error de configuración:

1. Revisar el mensaje registrado.
2. Corregir el archivo TOML.
3. Volver a enviar SIGHUP.
4. Confirmar que la configuración se valida correctamente.

Si se modificaron valores que requieren reiniciar componentes, realizar un reinicio controlado:

```bash
sudo systemctl restart ChuspaPulse
```

#### Consideraciones importantes

- SIGHUP vuelve a leer y validar el archivo de configuración.
- Si el archivo es inválido, ChuspaPulse conserva la configuración activa.
- Si la configuración es válida, se reemplaza la configuración activa.
- El servidor HTTP, Storage, Sampler, Logger y los umbrales de alerta conservan los valores utilizados al iniciar hasta que se reinicie el agente.
- Un mensaje de recarga exitosa no garantiza que todos los componentes hayan aplicado los nuevos valores.
- SIGHUP está disponible en plataformas que implementan esta señal, como Linux y macOS. En Windows no se registra este manejador.

#### Prevención

- Validar los archivos TOML antes de aplicar cambios.
- Mantener una copia de la última configuración funcional.
- Documentar qué parámetros requieren reinicio.
- Registrar los cambios realizados.
- Comprobar el estado del agente después de cada recarga.

### 4.5. Las métricas de hardware no aparecen en VM o Docker

**Severidad inicial:** SEV2 - Alta si faltan métricas críticas; SEV3 - Media si afecta únicamente a métricas complementarias.

#### Síntoma

ChuspaPulse funciona, pero algunas métricas de hardware no aparecen o muestran valores incompletos.

Puede suceder en máquinas virtuales y contenedores cuando el sistema operativo no expone determinados recursos o el proceso no tiene permisos suficientes.

#### Diagnóstico: comprobar recursos del sistema

Verificar información de CPU:

```bash
cat /proc/stat
```

Verificar información de memoria:

```bash
cat /proc/meminfo
```

Verificar estadísticas de red:

```bash
cat /proc/net/dev
```

Comprobar sensores térmicos:

```bash
ls -la /sys/class/thermal
```

Si se encuentra disponible:

```bash
sensors
```

#### Diagnóstico: entorno Docker

Comprobar si Docker está disponible:

```bash
docker info
```

Verificar el socket:

```bash
ls -l /var/run/docker.sock
```

Consultar los grupos del usuario:

```bash
groups
```

Comprobar si el proceso tiene acceso al socket:

```bash
test -r /var/run/docker.sock && echo "Socket accesible" || echo "Sin acceso al socket"
```

Revisar los registros:

```bash
sudo journalctl -u ChuspaPulse -n 100 --no-pager | grep -Ei 'collector|permission|denied|hardware|error'
```

#### Mitigación inmediata

Si el problema está relacionado con permisos:

1. Identificar qué archivo, dispositivo o socket no puede leer el proceso.
2. Revisar el usuario configurado en systemd o Docker.
3. Conceder únicamente los permisos necesarios.
4. Reiniciar el servicio cuando corresponda.

Si el problema está relacionado con sensores térmicos:

- Comprobar si el host expone sensores.
- Verificar si el sistema operativo invitado permite acceder a ellos.
- No asumir que una máquina virtual dispone de sensores físicos accesibles.

Si se ejecuta en Docker:

- Comprobar que los recursos del host necesarios estén disponibles en el contenedor.
- Revisar los volúmenes y permisos de montaje.
- Para el collector Docker, comprobar el acceso a `/var/run/docker.sock`.

No utilizar `--privileged` como solución predeterminada. Este modo concede privilegios elevados al contenedor y debe evitarse si basta con permisos o montajes más específicos.

#### Prevención

- Documentar los recursos disponibles en cada entorno.
- Validar los permisos antes del despliegue.
- Probar los collectors en el mismo tipo de entorno donde se ejecutará el agente.
- Diferenciar las métricas no disponibles de las métricas con valor cero.
- Revisar los permisos del socket Docker y limitar el acceso a usuarios de confianza.

### 4.6. El sampler presenta un consumo elevado de recursos

**Severidad inicial:** SEV3 - Media; SEV2 - Alta si afecta la estabilidad del servidor.

#### Síntoma

Se observa alguno de estos comportamientos:

- Consumo elevado de CPU por el proceso.
- Incremento del uso de memoria.
- Aumento de la carga del sistema.
- Retrasos en la recolección o persistencia de snapshots.
- Impacto en otros servicios del servidor.

El sampler ejecuta los collectors de forma secuencial, guarda los snapshots y espera el intervalo configurado antes de iniciar el siguiente ciclo.

El intervalo predeterminado de configuración es de 10 segundos.

#### Diagnóstico

Identificar el consumo del proceso:

```bash
top -p "$(pgrep -o -f chuspapulse)"
```

Consultar CPU y memoria:

```bash
ps -C chuspapulse -o pid,ppid,%cpu,%mem,rss,etime,cmd
```

Consultar carga del sistema:

```bash
uptime
```

Consultar el intervalo configurado:

```bash
grep -n -A3 '\[sampler\]' pulso.toml
```

Revisar los registros:

```bash
sudo journalctl -u ChuspaPulse -n 100 --no-pager | grep -Ei 'sampler|collector|error|snapshot'
```

Si el consumo de memoria aumenta de manera sostenida, se puede investigar el proceso con herramientas de diagnóstico:

```bash
valgrind --leak-check=full ./chuspapulse
```

Valgrind debe utilizarse en un entorno de diagnóstico controlado, no como una herramienta de ejecución normal en producción.

#### Mitigación inmediata

Si la frecuencia de muestreo es demasiado alta, aumentar el intervalo en la configuración.

Por ejemplo:

```toml
[sampler]
intervalo_segundos = 30
```

También se pueden evaluar intervalos mayores, de acuerdo con las necesidades de monitoreo.

Si el inicio utiliza la opción CLI `--interval`, comprobar su valor, ya que esta opción prevalece sobre `sampler.intervalo_segundos`.

Aplicar los cambios mediante el procedimiento de recarga y reinicio del escenario 4.4. Para que el sampler utilice el nuevo intervalo, será necesario reiniciar el agente.

Si el problema continúa:

1. Identificar qué collector consume más recursos.
2. Revisar la frecuencia y duración de las operaciones de recolección.
3. Comparar el consumo antes y después de los cambios.
4. Si existe riesgo para la estabilidad del servidor, detener el servicio de manera controlada y escalar el incidente.

#### Prevención

- Utilizar un intervalo de muestreo apropiado para el entorno.
- Medir el consumo de CPU y memoria después de cada despliegue.
- Evitar intervalos innecesariamente pequeños.
- Revisar los collectors que realizan operaciones costosas.
- Ejecutar pruebas de carga antes de desplegar cambios importantes.
- Investigar incrementos sostenidos de memoria con herramientas de depuración.

## 5. Criterios de escalamiento

El incidente debe escalarse cuando la mitigación inicial no restablezca el servicio o cuando exista riesgo de pérdida de información.

| Situación | Escalamiento | Acción requerida |
|---|---|---|
| `/ready` continúa en 503 después de revisar Storage y Sampler. | Equipo de desarrollo / responsable SRE. | Analizar excepciones y estado interno de los componentes. |
| El puerto está ocupado por un servicio desconocido o crítico. | Administrador de infraestructura. | Identificar al propietario del proceso antes de intervenir. |
| SQLite continúa bloqueado o presenta corrupción. | Responsable de base de datos / desarrollo. | Preservar archivos y copias de seguridad; analizar integridad y recuperación. |
| El disco continúa lleno después de la limpieza autorizada. | Administrador de infraestructura. | Revisar capacidad, crecimiento y política de retención. |
| SIGHUP falla repetidamente con configuración aparentemente válida. | Equipo de desarrollo. | Revisar validación, señales y registros de recarga. |
| Las métricas de hardware siguen ausentes después de comprobar permisos y recursos. | Infraestructura / desarrollo. | Revisar limitaciones del entorno y comportamiento del collector. |
| El sampler mantiene consumo elevado y afecta otros servicios. | Responsable SRE / desarrollo. | Analizar collectors, frecuencia de muestreo y perfiles de ejecución. |

### Escalamiento inmediato

Escalar sin esperar nuevas pruebas cuando se presente cualquiera de estas condiciones:

- Interrupción completa del servicio sin alternativa de monitoreo.
- Riesgo de pérdida o corrupción de datos.
- Consumo de recursos que comprometa otros servicios de producción.
- Incidente que afecte varios servidores.
- Imposibilidad de recuperar el servicio mediante procedimientos operativos seguros.
- Sospecha de acceso no autorizado o modificación no autorizada de archivos.

## 6. Verificación posterior a la recuperación

Una vez aplicado el procedimiento correspondiente, verificar:

### Estado del servicio

```bash
sudo systemctl status ChuspaPulse
```

### Disponibilidad HTTP

```bash
curl -i http://localhost:8080/health
curl -i http://localhost:8080/ready
```

### Disponibilidad de métricas

```bash
curl -i http://localhost:8080/metrics
```

### Registros recientes

```bash
sudo journalctl -u ChuspaPulse -n 100 --no-pager
```

### Almacenamiento

```bash
df -h
sqlite3 /ruta/a/chuspapulse.db "PRAGMA integrity_check;"
```

### Recursos del proceso

```bash
ps -C chuspapulse -o pid,%cpu,%mem,rss,etime,cmd
```

No cerrar el incidente hasta comprobar que el servicio se encuentra estable y que las funciones afectadas se han recuperado.

## 7. Registro del incidente

Para facilitar el análisis posterior, documentar como mínimo:

- Fecha y hora de detección.
- Servidor y entorno afectados.
- Versión de ChuspaPulse.
- Severidad asignada.
- Síntomas observados.
- Mensajes relevantes de los registros.
- Comandos de diagnóstico ejecutados.
- Causa identificada o hipótesis pendiente.
- Medidas de mitigación aplicadas.
- Resultado de las verificaciones posteriores.
- Acciones preventivas pendientes.

## 8. Referencias internas

- `docs/systemd.md`: administración del servicio y consulta de registros.
- `docs/troubleshooting.md`: problemas frecuentes y soluciones.
- `docs/diagnostico.md`: funcionamiento del endpoint de diagnóstico.
- `docs/configuracion_agente.md`: opciones de configuración y recarga mediante SIGHUP.
- `docs/casos-de-falla.md`: comportamiento ante errores de almacenamiento, permisos y puerto HTTP.
- `docs/collector-docker.md`: requisitos y limitaciones del collector Docker.
- `docs/checklist-produccion.md`: comprobaciones previas al despliegue.

