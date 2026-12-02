# Glosario de ChuspaPulse

Este glosario reúne los principales términos relacionados con ChuspaPulse, el monitoreo de sistemas operativos, la recolección de métricas y los conceptos técnicos de Linux.

| Término | Definición |
|---|---|
| `/proc` | Pseudo-sistema de archivos que muestra información del kernel y los procesos en tiempo real. ChuspaPulse utiliza archivos como `/proc/stat`, `/proc/meminfo`, `/proc/loadavg` y `/proc/net/dev` para recolectar métricas. |
| AlertaUmbral | Tipo de alerta que se activa cuando una métrica supera o cae por debajo de un valor definido. Se utiliza para detectar condiciones anómalas en el sistema. |
| Argumento de línea de comandos | Valor o instrucción que se pasa al programa al momento de ejecutarlo desde la terminal. |
| Build | Proceso de compilar y enlazar el código fuente de ChuspaPulse para generar el ejecutable final. |
| CMake | Herramienta multiplataforma para gestionar el proceso de construcción del proyecto. Genera los archivos necesarios para compilar ChuspaPulse en distintos sistemas operativos y entornos de desarrollo. |
| Compilador | Programa que traduce el código fuente escrito en C++ a código máquina ejecutable. |
| `cgroup` (Control Group) | Mecanismo de Linux que organiza procesos en grupos y limita o mide los recursos que utilizan. Permite interpretar el consumo de recursos de servicios agrupados o contenedores. |
| Compilador GCC (GNU Compiler Collection) | Compilador de código abierto compatible con C++ y soportado por ChuspaPulse en sistemas Linux y macOS. |
| Compilador MSVC (Microsoft Visual C++) | Compilador de C++ de Microsoft, compatible con ChuspaPulse en sistemas Windows. |
| `context switch` (cambio de contexto) | Cambio del procesador entre tareas. Muchos cambios pueden consumir tiempo de CPU y afectar la precisión de mediciones cortas. |
| Daemon | Programa que se ejecuta en segundo plano sin terminal interactivo. ChuspaPulse funciona como daemon para recolectar datos continuamente. |
| Directorio de build | Carpeta separada del código fuente donde CMake genera los archivos de compilación. |
| Estado del sistema | Conjunto de métricas que describe la situación actual del hardware y los procesos en ejecución. |
| Flag | Opción que se le pasa al compilador para modificar su comportamiento, como activar optimizaciones o seleccionar el estándar de C++ durante la construcción de ChuspaPulse. |
| `file descriptor` (FD) | Número entero que identifica un recurso abierto de un proceso, como un archivo o una conexión de red. |
| FormatterCSV | Componente encargado de exportar o presentar las métricas recolectadas en formato CSV (Comma-Separated Values). |
| FormatterPrometheus | Componente encargado de exponer las métricas en un formato compatible con Prometheus para monitoreo y observabilidad. |
| FormatterText | Componente encargado de mostrar las métricas en formato de texto legible para usuarios. |
| `hugepages` | Páginas de memoria de gran tamaño que reducen el trabajo administrativo de memoria en aplicaciones grandes. |
| `inode` | Estructura del sistema de archivos que guarda información sobre archivos o directorios, como permisos y ubicación de datos. |
| ICollector | Interfaz base en C++ que define el contrato para todos los recolectores de métricas. |
| `I/O wait` (espera de entrada/salida) | Tiempo que la CPU espera a que finalicen operaciones de entrada/salida, como lecturas o escrituras en disco. |
| Load Average (promedio de carga) | Métrica que representa el promedio de tareas ejecutándose o esperando CPU durante intervalos de 1, 5 y 15 minutos. ChuspaPulse obtiene esta información mediante `/proc/loadavg`. |
| Memoria RAM | Memoria de acceso aleatorio del sistema. ChuspaPulse monitorea su uso total, la cantidad utilizada y la disponible. |
| MetricSnapshot | Estructura que almacena una medición con su valor, marca de tiempo y tipo. |
| Núcleo (Core) | Unidad de procesamiento individual dentro de una CPU. ChuspaPulse reporta la cantidad de núcleos como parte del monitoreo del procesador. |
| `page fault` (fallo de página) | Ocurre cuando un proceso requiere una página de memoria que no está cargada, obligando a traerla de RAM o swap. |
| Proceso | Instancia de un programa en ejecución dentro del sistema operativo. ChuspaPulse informa la cantidad de procesos activos como parte del resumen del estado del sistema. |
| RAII | Idioma de C++: adquiere recursos al crear un objeto y los libera al destruirlo. |
| Red | Infraestructura de comunicación del sistema. ChuspaPulse monitorea las métricas relacionadas con el tráfico de red. |
| Rendimiento | Capacidad del sistema o del programa para ejecutar tareas de manera rápida y eficiente. ChuspaPulse está diseñado con un enfoque en alto rendimiento gracias al uso de C++. |
| RSS (Resident Set Size) | Cantidad de memoria física que un proceso mantiene cargada en RAM. |
| Sistema operativo | Software base que administra los recursos del hardware. ChuspaPulse es compatible con Windows, Linux y macOS, y adapta su monitoreo según el sistema donde se ejecuta. |
| `scraping` (contexto Prometheus) | Extracción periódica de métricas desde un endpoint HTTP. |
| `shared_ptr` | Puntero inteligente que gestiona memoria compartida mediante un recuento de referencias. |
| `socket` | Punto de comunicación que permite el intercambio de datos entre procesos en la misma máquina o en una red. |
| `swap` | Espacio en disco usado como memoria auxiliar cuando la RAM se agota. |
| Umbral (Threshold) | Valor de referencia utilizado para comparar métricas y determinar si debe activarse una alerta. |
| Uptime | Tiempo continuo durante el cual el sistema ha permanecido en funcionamiento sin reiniciarse. ChuspaPulse puede recolectar esta métrica para monitorear el estado del sistema. |
| VSZ (Virtual Size) | Tamaño total de memoria virtual asociada a un proceso, incluyendo memoria usada, reservada o compartida. |
| CPU usage (uso de CPU) | Porcentaje de tiempo que el procesador dedica a ejecutar tareas activas. ChuspaPulse calcula esta métrica a partir de `/proc/stat`. |