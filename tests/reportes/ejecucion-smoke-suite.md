# Informe de ejecución: suite manual de smoke test para binario y servidor HTTP

- **Issue:** #2056
- **Plan:** `tests/casos/regresion/smoke-suite.md`

## 1. Datos generales

- **Ejecutor:** Shadogshow
- **Fecha:** 2026-12-25
- **Sistema operativo:** Linux Mint 22.3
- **Kernel:** 7.0.0-56-generic
- **Versión de Git:** 2.43.0
- **Versión de CMake:** 3.28.3
- **Versión del compilador:** g++ 13.3.0
- **Versión de Docker:** 29.1.3
- **Versión de curl:** 8.5.0
- **Versión de SQLite:** 3.45.1
- **Versión de Python:** 3.12.3
- **Commit SHA probado:** `1f14b15a9993cf82eb61934169545a83f03cf028` (`dev`)
- **Duración de compilación:** 299 s en Linux nativo; 423 s en Docker, incluidas las comprobaciones de la imagen
- **Duración de ejecución funcional:** 1 s aproximadamente por entorno

## 2. Notas de ejecución

- Se usó un clon limpio de `dev`. Los pasos del plan se ejecutaron desde un script, primero en Linux nativo y después en Docker.
- **PULSE-SMK-01:** se compiló con `--parallel 6` para limitar los procesos simultáneos.
- **PULSE-SMK-02:** se añadieron `--memory 10g --memory-swap 10g` a `docker build` para limitar la memoria. Se usó el constructor clásico (`DOCKER_BUILDKIT=0`) porque `buildx` no estaba instalado.
- **PULSE-SMK-04:** los comandos `ss`, de estado y de logs se ejecutaron después de PULSE-SMK-09, para que ese caso consultara `/metrics` justo tras el arranque.
- En las evidencias, `<smoke>` es el directorio temporal, `<repo>` el clon, y `<hostname>` y `<usuario>` los datos del equipo.
- Al terminar se eliminó el contenedor de prueba.

## 3. Resultados por caso

Los archivos de evidencia están en `tests/manuales/evidencias/smoke-suite/`. Los casos 03 a 11 tienen un archivo por entorno: `-native.txt` y `-docker.txt`.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| --- | --- | --- | --- | --- |
| PULSE-SMK-01 | CMake configura y compila con código 0; existe el binario ejecutable | Pasa | `PULSE-SMK-01.txt` | |
| PULSE-SMK-02 | La imagen se construye con código 0 y contiene `/usr/local/bin/chuspapulse` ejecutable | Pasa | `PULSE-SMK-02.txt` | |
| PULSE-SMK-03 | Nativo y Docker: código 0, JSON válido con `timestamp` y métricas; el proceso termina solo | Pasa | `PULSE-SMK-03-native.txt`, `PULSE-SMK-03-docker.txt` | |
| PULSE-SMK-04 | Nativo y Docker: el agente sigue activo, escucha en el puerto 8080 y registra el inicio del servidor | Pasa | `PULSE-SMK-04-native.txt`, `PULSE-SMK-04-docker.txt` | |
| PULSE-SMK-05 | Nativo y Docker: HTTP 200, `application/json` y JSON válido con `status: "ok"` | Pasa | `PULSE-SMK-05-native.txt`, `PULSE-SMK-05-docker.txt` | |
| PULSE-SMK-06 | Nativo y Docker: HTTP 200 con `storage: true` y `sampler: true` | Pasa | `PULSE-SMK-06-native.txt`, `PULSE-SMK-06-docker.txt` | |
| PULSE-SMK-07 | Nativo y Docker: HTTP 200 con métricas en formato Prometheus | Pasa | `PULSE-SMK-07-native.txt`, `PULSE-SMK-07-docker.txt` | |
| PULSE-SMK-08 | Nativo y Docker: base no vacía, `integrity_check` devuelve `ok` y `snapshots` tiene 1 registro | Pasa | `PULSE-SMK-08-native.txt`, `PULSE-SMK-08-docker.txt` | |
| PULSE-SMK-09 | Nativo y Docker: la primera consulta ya devuelve HTTP 200 con métricas (no se observó el 503); la segunda también | Pasa | `PULSE-SMK-09-native.txt`, `PULSE-SMK-09-docker.txt` | |
| PULSE-SMK-10 | Nativo y Docker: HTTP 400 con `parametros no soportados`; `/health` sigue en 200 | Pasa | `PULSE-SMK-10-native.txt`, `PULSE-SMK-10-docker.txt` | |
| PULSE-SMK-11 | Nativo y Docker: termina con código 0, registra `chuspapulse detenido correctamente.` y libera el puerto 8080 | Pasa | `PULSE-SMK-11-native.txt`, `PULSE-SMK-11-docker.txt` | |

## 4. Resumen de ejecución

- **Total de casos planificados:** 11
- **Casos ejecutados:** 11
- **Casos que pasan:** 11
- **Casos que fallan:** 0
- **Casos bloqueados:** 0
- **Bugs registrados:** ninguno
- **Conclusión:** el commit probado compila, arranca, expone métricas, guarda datos en SQLite y se cierra correctamente en Linux nativo y en Docker.
