# Colectores: arquitectura y ciclo de vida

## Visión general

El subsistema de recolección obtiene métricas del sistema operativo. Cada categoría de métrica (CPU, memoria, disco, red, procesos, carga del sistema y temperatura) se lee desde una fuente del sistema y se normaliza antes de entregarse al resto de ChuspaPulse.

La interfaz `ICollector` define el contrato común. `SystemMonitor` mantiene una lista de colectores registrados y los invoca sin conocer sus detalles internos.

Cada colector opera de manera independiente y es responsable de manejar sus propios errores de recolección. Las métricas obtenidas pueden combinarse en un `Snapshot` consolidado.

## Implementaciones de `ICollector`

- **Clases propias:** batería, CPU, disco, memoria y red implementan `ICollector` directamente. Linux y Windows tienen implementaciones separadas en `src/platform/`.
- **Adaptadores en `main.cpp`:** procesos, carga promedio, uptime y temperatura están implementados como funciones y se envuelven en clases que heredan de `ICollector`.
- **Registro:** cada colector se registra mediante `SystemMonitor::addCollector()`.

## La interfaz `ICollector`

Definida en `src/collectors/icollector.hpp`:

```cpp
class ICollector {
 public:
  virtual ~ICollector() = default;
  virtual std::string nombre() const = 0;
  virtual std::vector<core::Metrica> recolectar() = 0;
};
```

- **`nombre()`:** devuelve el identificador del colector, por ejemplo, `"cpu"`.
- **`recolectar()`:** ejecuta una medición y devuelve las métricas obtenidas.
- **Destructor virtual:** permite destruir colectores mediante un puntero a `ICollector`.

### Manejo de errores

La interfaz documenta que `recolectar()` puede lanzar `ErrorRecoleccion`, definido en `src/collectors/error_recoleccion.hpp`, que extiende `std::runtime_error`.

Algunas funciones de lectura también pueden lanzar directamente `std::runtime_error` cuando la fuente no existe o tiene un formato inválido.

## Flujo de datos

```mermaid
flowchart LR
    A["Linux: /proc, /sys y statvfs"] --> C["Colectores"]
    B["Windows: APIs de Win32"] --> C
    C --> M["Métricas"]
    M --> S["SystemMonitor"]
```

## Ciclo de vida de una recolección

1. Al iniciar, los colectores se crean y se registran en `SystemMonitor` con `addCollector()`.
2. En cada ciclo, `SystemMonitor` invoca `recolectar()` en cada colector registrado.
3. El colector lee su fuente del sistema.
4. Normaliza los valores (porcentajes, bytes, etc.) y devuelve un vector de `Metrica`.
5. Si la fuente no está disponible o su formato es inválido, puede lanzar una excepción.

## Collectors disponibles

| Nombre | Archivo | Fuente de datos Linux | Métricas |
|---|---|---|---|
| CPU | `src/collectors/cpu/cpu_usage.cpp` | `/proc/stat` | `cpu.usage` |
| Memoria | `src/collectors/memory/ram_usage.cpp` | `/proc/meminfo` | `ram.total`, `ram.used`, `ram.available` |
| Disco | `src/collectors/disk/disk_usage.cpp` | `statvfs()` | `disk.total`, `disk.used`, `disk.free` |
| Red | `src/collectors/network/net_usage.cpp` | `/proc/net/dev` | `net.rx_bytes`, `net.tx_bytes` |
| Carga promedio | `src/collectors/loadavg/loadavg_collector.cpp` | `/proc/loadavg` | `load.load1`, `load.load5`, `load.load15` |
| Procesos | `src/collectors/procesos/proc_collector.cpp` | `/proc/stat`, `/proc/loadavg` | `procs.running`, `procs.blocked`, `procs.total` |
| Temperatura | `src/collectors/temperatura/temp_collector.cpp` | `/sys/class/thermal/thermal_zone0/temp` | `temp.cpu_celsius`, `temp.zona` |

## Fuentes del sistema por colector

| Colector | Linux | Windows |
|---|---|---|
| CPU | `/proc/stat` | `GetSystemTimes`, `GetSystemInfo` |
| Memoria | `/proc/meminfo` | Sin implementación específica |
| Disco | `statvfs` | Sin implementación específica |
| Red | `/proc/net/dev` | Sin implementación específica |
| Carga promedio | `/proc/loadavg` | Sin implementación específica |
| Batería | `/sys/class/power_supply/BAT0` | Sin implementación específica |
| Temperatura | `/sys/class/thermal/thermal_zone0/temp` | Sin implementación específica |
| Uptime | `/proc/uptime` | `GetTickCount64` |

### CPU

- **Linux:** lee la primera línea de `/proc/stat` dos veces y calcula el uso mediante la diferencia entre las lecturas.
- **Windows:** utiliza `GetSystemTimes` para obtener los tiempos del procesador. Los cores se obtienen con `GetSystemInfo`.

## Cómo agregar un nuevo colector

1. **Crear los archivos de implementación**
   - Crea un directorio en `src/collectors/` con el nombre del nuevo colector.
   - Crea los archivos `.hpp` y `.cpp` correspondientes.

2. **Implementar la interfaz `ICollector`**
   - Crea una clase que herede de `ICollector`.
   - Implementa `nombre()` y `recolectar()`.
   - Maneja los errores apropiadamente.

3. **Registrar en CMakeLists.txt**
   - Agrega el subdirectorio del nuevo colector al `CMakeLists.txt` principal.
   - Configura su compilación en el directorio correspondiente.

4. **Registrar en SystemMonitor**
   - Crea una instancia del colector.
   - Regístrala usando `SystemMonitor::addCollector()`.
   - Incluye el header correspondiente.

5. **Probar el colector**
   - Compila con `cmake --build build`.
   - Ejecuta las pruebas con `ctest --test-dir build`.
   - Verifica las métricas en los endpoints `/metrics` y `/metrics/history`.

## Fuentes de datos del kernel

| Fuente | Descripción |
|---|---|
| `/proc/stat` | Estadísticas del sistema, CPU y procesos. |
| `/proc/meminfo` | Información de memoria física y swap. |
| `/proc/net/dev` | Estadísticas de interfaces de red. |
| `statvfs()` | Estadísticas de sistemas de archivos. |
| `/sys/class/thermal/thermal_zone0/temp` | Temperatura del procesador en milicelsius. |

Estas fuentes permiten obtener información del sistema Linux mediante archivos virtuales del kernel y llamadas al sistema.