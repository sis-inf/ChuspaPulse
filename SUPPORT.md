# Soporte

Esta guía explica qué datos aportar y a dónde acudir cuando tengas un problema con ChuspaPulse, por ejemplo con la compilación en C++17 o con los colectores de métricas.

## 1. Antes de reportar

Revisa estos recursos, porque la mayoría de los problemas ya tienen respuesta:

- [Manual de usuario](docs/instalacion.md): instalación, compilación y ejecución.
- [Preguntas frecuentes](docs/preguntas-frecuentes.md) y [preguntas frecuentes de producción](docs/preguntas-frecuentes-produccion.md).
- [Solución de problemas](docs/troubleshooting.md).
- [Despliegue con Docker](docs/docker.md) y [colector Docker](docs/collector-docker.md).
- [Índice general de la documentación](docs/indice-general.md).
- [README](README.md), que incluye el estado por plataforma (Linux, Windows y macOS).

## 2. Datos mínimos para pedir ayuda

Incluye siempre:

1. Una descripción clara del problema.
2. Los pasos exactos para reproducirlo.
3. El resultado esperado y el resultado obtenido.
4. El comando que ejecutaste y su salida completa (errores incluidos).
5. La información de tu entorno, según la plataforma (sección siguiente).

## 3. Comandos para recolectar el diagnóstico

### Linux

```bash
uname -a
g++ --version
cmake --version
./build/bin/chuspapulse --version
```

### Docker

```bash
docker --version
docker logs <nombre-del-contenedor>
docker inspect <nombre-del-contenedor>
```

Indica también la imagen utilizada y el comando con el que iniciaste el contenedor.

### Windows

```bat
ver
g++ --version
cmake --version
build\bin\chuspapulse.exe --version
```

Si usas Visual Studio, indica la versión de MSVC. Ten en cuenta que el soporte de Windows está en desarrollo (consulta el [README](README.md)).

### Errores de compilación

Adjunta la salida completa de:

```bash
cmake -S . -B build
cmake --build build
```

Si es larga, pega solo las primeras líneas de error, que suelen indicar la causa.

## 4. Configuración (`pulso.toml`) sanitizada

Si el problema está relacionado con la configuración, adjunta tu `pulso.toml`, pero **antes de compartirlo elimina o reemplaza** cualquier dato sensible:

- Claves, contraseñas o tokens (por ejemplo, una API key).
- Rutas que revelen nombres de usuario o de servidores internos.
- Direcciones IP o nombres de host privados.

Reemplaza los valores por marcadores como `<oculto>`.

## 5. Dónde reportar

- **Errores, dudas y mejoras:** abre un issue en el repositorio, [sis-inf/ChuspaPulse](https://github.com/sis-inf/ChuspaPulse/issues), con los datos de la sección 2 y 3. Busca antes si ya existe uno igual.
- **Vulnerabilidades de seguridad:** **no** las publiques en un issue público. Sigue el procedimiento de [security/SECURITY.md](security/SECURITY.md).
- **Quieres contribuir:** lee [CONTRIBUTING.md](CONTRIBUTING.md).
