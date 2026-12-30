# Auditoría de privilegios del contenedor Docker y systemd

## 1. Objetivo

Esta revisión analiza la configuración del contenedor Docker y el despliegue de ChuspaPulse en Kubernetes, con el objetivo de identificar riesgos relacionados con privilegios, permisos, imágenes y acceso a recursos del host.

La auditoría se basa en el `Dockerfile` y los manifiestos de despliegue disponibles en el repositorio.

## 2. Auditoría del Dockerfile

### 2.1 Imagen base

En las líneas 9 y 32 del `Dockerfile` se utiliza:

```dockerfile
FROM ubuntu:22.04
```

La imagen se identifica mediante una etiqueta, pero no mediante un digest inmutable.

**Recomendación:**
- Fijar la imagen base mediante digest para garantizar la reproducibilidad.
- Mantener la imagen base actualizada con parches de seguridad.
- Revisar periódicamente las vulnerabilidades de la imagen.

### 2.2 Construcción multi-stage

El Dockerfile utiliza dos etapas:

- `builder`, líneas 9-27.
- Imagen final, líneas 32-51.

La etapa de compilación instala herramientas como CMake, G++, Git y SQLite de desarrollo (líneas 13-20).

La imagen final instala únicamente `libsqlite3-0` como dependencia de ejecución (líneas 34-36) y copia el binario compilado desde la etapa anterior (línea 41).

**Evaluación:** la separación entre compilación y ejecución reduce la cantidad de herramientas presentes en la imagen final.

**Recomendación:**
- Mantener la construcción multi-stage.
- Evitar instalar compiladores y herramientas de desarrollo en la imagen final.
- Revisar que el contexto de compilación no incluya archivos innecesarios o sensibles.

### 2.3 Usuario de ejecución

En las líneas 37 y 49 se crea y utiliza el usuario:

```dockerfile
useradd --system --no-create-home --shell /usr/sbin/nologin chuspapulse
USER chuspapulse
```

**Evaluación:** el contenedor está configurado para ejecutar la aplicación como un usuario no privilegiado, en lugar de root.

**Recomendación:**
- Mantener la ejecución como `chuspapulse`.
- Verificar que el usuario tenga únicamente los permisos necesarios.
- Considerar definir un UID y GID explícitos para facilitar la configuración de permisos en despliegues.

### 2.4 Permisos de /data

En las líneas 38-39 se crea el directorio `/data` y se asigna al usuario `chuspapulse`.

En la línea 45 se establece `/data` como directorio de trabajo.

**Evaluación:** la aplicación dispone de un directorio destinado a almacenar la base de datos SQLite.

**Recomendación:**
- Mantener permisos de escritura únicamente en el volumen de datos.
- Evitar conceder permisos de escritura sobre el resto del sistema de archivos.
- Verificar que los volúmenes montados tengan permisos compatibles con el UID/GID de ejecución.

### 2.5 Paquetes instalados

La etapa builder instala herramientas de compilación y dependencias de desarrollo (líneas 13-20).

La imagen final instala `libsqlite3-0` (líneas 34-36).

**Evaluación:** las herramientas de compilación no se copian directamente a la imagen final.

**Recomendación:**
- Mantener el conjunto de paquetes runtime al mínimo.
- Revisar periódicamente las dependencias instaladas.
- Evitar instalar herramientas de diagnóstico o administración que no sean necesarias para ejecutar la aplicación.

### 2.6 HEALTHCHECK

El Dockerfile no declara una instrucción `HEALTHCHECK`.

**Recomendación:**
- Evaluar un mecanismo de comprobación de salud para detectar procesos que no respondan.
- En Kubernetes, configurar probes de disponibilidad y vitalidad.
- Evitar añadir herramientas innecesarias a la imagen final únicamente para realizar comprobaciones.

## 3. Auditoría del despliegue Kubernetes

Archivo revisado: `examples/kubernetes/daemonset.yaml`.

### 3.1 Imagen del contenedor

En las líneas 18-19 se declara:

```yaml
image: chuspapulse:latest
imagePullPolicy: IfNotPresent
```

**Hallazgo:** se utiliza la etiqueta mutable `latest` junto con `IfNotPresent`.

**Recomendación:**
- Utilizar una etiqueta de versión específica o un digest.
- Evitar depender de una etiqueta mutable para despliegues reproducibles.
- Definir una política de descarga coherente con la estrategia de publicación de imágenes.

### 3.2 SecurityContext

El manifiesto no declara un `securityContext` para el contenedor ni para el Pod.

**Recomendación:** establecer explícitamente las siguientes restricciones:

- Ejecutar como usuario no root.
- Configurar `allowPrivilegeEscalation: false`.
- Configurar `readOnlyRootFilesystem: true`, siempre que la aplicación pueda ejecutarse con el sistema de archivos raíz de solo lectura.
- Eliminar todas las capabilities mediante `drop: ["ALL"]`.
- No habilitar `privileged`.
- Evitar compartir el namespace de procesos del host.
- No utilizar `hostPath` salvo que exista una necesidad documentada.

### 3.3 Volumen de datos

En las líneas 25-27 se monta el volumen `storage` en `/data`.

En las líneas 29-32 se utiliza un PersistentVolumeClaim llamado `chuspapulse-storage`.

**Evaluación:** el manifiesto utiliza un PVC para persistencia y no declara un montaje `hostPath`.

**Recomendación:**
- Mantener el almacenamiento de datos separado del sistema de archivos raíz.
- Asegurar que el volumen sea escribible por el usuario no privilegiado.
- Revisar los permisos del volumen y la política de acceso.
- Evitar montar directorios sensibles del host.

### 3.4 Probes

El manifiesto no declara probes de Kubernetes.

**Recomendación:**
- Configurar `readinessProbe` para determinar cuándo la aplicación está lista.
- Configurar `livenessProbe` para detectar procesos que no responden.
- Considerar `startupProbe` si el inicio de la aplicación puede ser lento.

## 4. Checklist de endurecimiento Docker

- [ ] Utilizar una imagen base actualizada y fijada por digest.
- [x] Ejecutar el proceso como usuario no privilegiado.
- [x] Utilizar construcción multi-stage.
- [ ] Mantener la imagen runtime con el mínimo de paquetes.
- [ ] Configurar `--cap-drop=ALL`.
- [ ] Configurar `--security-opt=no-new-privileges`.
- [ ] Utilizar `--read-only` cuando sea compatible.
- [ ] Montar `/data` como volumen persistente y escribible.
- [ ] Evitar el modo `--privileged`.
- [ ] Evitar montar el socket Docker dentro del contenedor.
- [ ] Revisar el contexto de construcción y utilizar `.dockerignore`.
- [ ] Evaluar un mecanismo de health check.

## 5. Checklist de endurecimiento Kubernetes

- [ ] Utilizar una imagen versionada o fijada por digest.
- [ ] Configurar `runAsNonRoot: true`.
- [ ] Definir `runAsUser` y `runAsGroup` compatibles con la imagen.
- [ ] Configurar `allowPrivilegeEscalation: false`.
- [ ] Configurar `capabilities.drop: ["ALL"]`.
- [ ] Configurar `readOnlyRootFilesystem: true`.
- [ ] No utilizar `privileged: true`.
- [ ] Evitar `hostPath` salvo necesidad justificada.
- [ ] Configurar probes de disponibilidad y vitalidad.
- [ ] Revisar permisos del volumen `/data`.
- [ ] Aplicar una política de seguridad de Pod adecuada al clúster.

## 6. Auditoría con Hadolint

Hadolint permite analizar el Dockerfile y detectar posibles problemas de buenas prácticas.

Ejecutar:

```bash
hadolint Dockerfile
```

Se recomienda revisar las advertencias generadas y documentar las excepciones justificadas.

## 7. Auditoría con Trivy

Trivy permite analizar vulnerabilidades de imágenes y componentes.

Construir la imagen:

```bash
docker build -t chuspapulse:security-review .
```

Analizar la imagen:

```bash
trivy image chuspapulse:security-review
```

También puede analizarse el Dockerfile:

```bash
trivy config Dockerfile
```

Se recomienda revisar las vulnerabilidades detectadas, priorizar las críticas y altas, y actualizar las dependencias cuando corresponda.

## 8. Conclusión

El Dockerfile de ChuspaPulse presenta medidas positivas de seguridad, como la construcción multi-stage, la separación entre herramientas de compilación y dependencias runtime, y la ejecución mediante el usuario no privilegiado `chuspapulse`.

Sin embargo, se identifican oportunidades de endurecimiento relacionadas con la fijación de la imagen base, la ausencia de `HEALTHCHECK` y la configuración explícita de restricciones de seguridad en Kubernetes.

El manifiesto Kubernetes utiliza un DaemonSet y un PersistentVolumeClaim para almacenar los datos, pero no declara un `securityContext` ni probes.

Se recomienda aplicar las medidas de mínimo privilegio descritas en esta auditoría y mantener revisiones periódicas de las imágenes y configuraciones de despliegue.

