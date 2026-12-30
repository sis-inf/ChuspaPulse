# Guía de Despliegue

## Prerrequisitos

- CMake 3.16 o superior.
- Un compilador con soporte de C++17 (por ejemplo, `g++`).
- SQLite (en Linux, el paquete de desarrollo `libsqlite3-dev`).
- Git y conexión a internet durante la configuración: CMake descarga las dependencias (httplib, nlohmann_json, tomlplusplus y SQLiteCpp) con `FetchContent`.

## Entornos

### Local

Desde la raíz del repositorio, genera el proyecto y compílalo:

```bash
cmake -B build -S .
cmake --build build
```

El ejecutable queda en `build/bin/chuspapulse`. Para ejecutarlo:

```bash
./build/bin/chuspapulse
```

Por defecto, el servidor HTTP escucha en el puerto `8080`. El intervalo entre muestreos y el resto de opciones se cambian con el archivo de configuración o con variables de entorno.

### Producción

En producción, ChuspaPulse puede ejecutarse como servicio para que se inicie con el equipo y se reinicie si falla. También puede ejecutarse mediante Docker.

**Como servicio de systemd**

#### 1. Compilar para producción

Se recomienda compilar el proyecto en modo Release:

```bash
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

#### 2. Crear un usuario del sistema

Por seguridad, se recomienda no ejecutar ChuspaPulse como root. Se puede crear un usuario dedicado:

```bash
sudo useradd --system --no-create-home --shell /usr/sbin/nologin chuspapulse
```

Verifica su creación:

```bash
id chuspapulse
```

#### 3. Crear el directorio de la aplicación

```bash
sudo mkdir -p /opt/chuspapulse
sudo chown chuspapulse:chuspapulse /opt/chuspapulse
```

Copia el binario compilado:

```bash
sudo cp build/bin/chuspapulse /opt/chuspapulse/
sudo chown chuspapulse:chuspapulse /opt/chuspapulse/chuspapulse
```

#### 4. Crear el archivo de unidad systemd

Crea el archivo:

```bash
sudo nano /etc/systemd/system/chuspapulse.service
```

Contenido:

```ini
[Unit]
Description=ChuspaPulse Monitoring Service
After=network.target

[Service]
Type=simple
User=chuspapulse
Group=chuspapulse
WorkingDirectory=/opt/chuspapulse
ExecStart=/opt/chuspapulse/chuspapulse
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
```

Guarda el archivo y sal del editor.

#### 5. Instalar y activar el servicio

Recarga la configuración de systemd:

```bash
sudo systemctl daemon-reload
```

Habilita el inicio automático:

```bash
sudo systemctl enable chuspapulse
```

Inicia el servicio:

```bash
sudo systemctl start chuspapulse
```

#### 6. Verificar el estado y consultar registros

```bash
sudo systemctl status chuspapulse
```

Para consultar los registros:

```bash
sudo journalctl -u chuspapulse
```

Para seguirlos en tiempo real:

```bash
sudo journalctl -u chuspapulse -f
```

#### 7. Actualizar el binario

Cuando exista una nueva versión, detén el servicio:

```bash
sudo systemctl stop chuspapulse
```

Reemplaza el binario:

```bash
sudo cp build/bin/chuspapulse /opt/chuspapulse/chuspapulse
```

Inicia nuevamente:

```bash
sudo systemctl start chuspapulse
```

Verifica su estado:

```bash
sudo systemctl status chuspapulse
```

#### 8. Buenas prácticas de seguridad

- No ejecutar el servicio como root.
- Utilizar un usuario dedicado (`chuspapulse`).
- Limitar los permisos de escritura a los directorios necesarios.
- Mantener actualizado el sistema operativo.
- Revisar periódicamente los registros mediante `journalctl`.
- Otorgar únicamente las capacidades necesarias si el servicio requiere acceso especial a recursos del sistema.

**Nota:** Antes de utilizar esta configuración, comprueba que las rutas del binario y del directorio de trabajo coincidan con tu instalación.

**Como servicio de Docker**

El `Dockerfile` del repositorio compila el binario en modo Release y lo ejecuta con un usuario sin privilegios:

```bash
docker build -t chuspapulse .
docker run -d -p 8080:8080 -v chuspapulse-data:/data chuspapulse
```

## Datos importantes de configuración

- **Puerto:** el valor por defecto es `8080`, definido en `config.servidor.puerto`.
- **Base de datos:** las métricas se guardan en un archivo SQLite. Por defecto es `chuspapulse.db`, relativo al directorio de ejecución. Se puede cambiar con `CHUSPAPULSE_STORAGE_RUTA_DB` o con `storage.ruta_db`.
- **Configuración:** el archivo `pulso.toml` del repositorio contiene los valores por defecto de las opciones.

## Variables de entorno

| Variable | Descripción | Ejemplo |
|---|---|---|
| `CHUSPAPULSE_SERVIDOR_HOST` | Dirección en la que escucha el servidor HTTP (por defecto `0.0.0.0`) | `127.0.0.1` |
| `CHUSPAPULSE_SERVIDOR_PUERTO` | Puerto del servidor HTTP (por defecto `8080`) | `9090` |
| `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS` | Intervalo entre muestreos, en segundos; debe ser mayor que 0 (por defecto `10`) | `30` |
| `CHUSPAPULSE_STORAGE_RUTA_DB` | Ruta del archivo SQLite (por defecto `chuspapulse.db`) | `/data/chuspapulse.db` |
| `CHUSPAPULSE_NIVEL_LOG` | Nivel de log: `debug`, `info`, `warn` o `error` (por defecto `info`) | `debug` |
| `CHUSPAPULSE_OUTPUT_FORMAT` | Formato de salida del modo `--once`: `json`, `csv` o `prometheus` (por defecto `json`) | `prometheus` |

## Solución de problemas comunes

### CMake falla al descargar las dependencias

La configuración descarga las dependencias con `FetchContent`, así que necesita Git y acceso a internet. Instala Git, comprueba la conexión y vuelve a ejecutar `cmake -B build -S .`.

### CMake no encuentra SQLite

Instala el paquete de desarrollo de SQLite (en Debian y Ubuntu, `sudo apt install libsqlite3-dev`) y vuelve a generar el proyecto.

### No se encuentra el ejecutable

El binario se genera en `build/bin/`. Ejecuta `./build/bin/chuspapulse`.

### Error "Valor inválido para puerto"

Revisa el valor de `servidor.puerto` o `CHUSPAPULSE_SERVIDOR_PUERTO` y utiliza un número de puerto válido.

### Error "Valor inválido para intervalo_segundos"

El intervalo del sampler debe ser mayor que 0. Revisa `sampler.intervalo_segundos` o `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS`.

### Error "Valor inválido para output_format"

El formato de salida solo admite `json`, `csv` o `prometheus`. Revisa `output_format` o `CHUSPAPULSE_OUTPUT_FORMAT`.
