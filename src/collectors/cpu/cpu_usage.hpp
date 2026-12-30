#ifndef CHUSPAPULSE_CPU_CPU_USAGE_HPP
#define CHUSPAPULSE_CPU_CPU_USAGE_HPP

#include <cstdint>
#include <string>

/// @brief Estructura que representa los contadores de tiempo de CPU
/// obtenidos desde la primera línea de /proc/stat.
/// Cada campo representa tiempo acumulado en distintos estados.
struct ContadoresCPU {
  uint64_t usuario{};     ///< Tiempo en modo usuario
  uint64_t nice{};        ///< Tiempo en modo usuario con prioridad ajustada
  uint64_t sistema{};     ///< Tiempo en modo kernel (sistema)
  uint64_t ocioso{};      ///< Tiempo en estado idle (sin uso)
  uint64_t espera_io{};   ///< Tiempo esperando operaciones de entrada/salida (I/O)
  uint64_t irq{};         ///< Tiempo atendiendo interrupciones de hardware
  uint64_t softirq{};     ///< Tiempo atendiendo interrupciones de software
  uint64_t robado{};      ///< Tiempo "robado" por otras máquinas virtuales
};

/// @brief Lee y parsea la primera línea del archivo /proc/stat.
/// @param ruta Ruta al archivo (por defecto "/proc/stat").
/// @return Estructura ContadoresCPU con los valores leídos.
/// @throws chuspapulse::collectors::ErrorRecoleccion si la ruta está vacía, el
///         archivo no se puede abrir, no tiene líneas legibles, la etiqueta no
///         es "cpu" o los campos numéricos están incompletos o corruptos.
/// @note Ante un fallo no aborta el proceso: registra un mensaje descriptivo en
///       std::cerr y lanza la excepción para que el llamador la maneje.
ContadoresCPU LeerEstadisticasCPU(const std::string& ruta = "/proc/stat");

/// @brief Calcula la suma total de ticks de CPU.
/// @param c Estructura con contadores de CPU.
/// @return Total de ticks acumulados.
uint64_t CalcularTicksTotales(const ContadoresCPU& c);

/// @brief Calcula los ticks correspondientes al tiempo ocioso.
/// @param c Estructura con contadores de CPU.
/// @return Ticks ociosos (idle + iowait).
uint64_t CalcularTicksOciosos(const ContadoresCPU& c);

/// @brief Calcula el uso de CPU (0.0 - 100.0) a partir del delta entre dos
/// muestras de contadores. No duerme ni lee archivos.
/// @return 0.0 si el total no avanzó o si los contadores retrocedieron.
double CalcularUsoCPU(const ContadoresCPU& anterior, const ContadoresCPU& actual);

/// @brief Calcula el uso de CPU en porcentaje (0.0 - 100.0) sin bloquear.
/// Compara la lectura actual de /proc/stat con la de la llamada anterior.
/// La primera llamada no tiene referencia previa y devuelve 0.0.
/// @note No propaga excepciones: si falla la lectura registra un mensaje en
///       std::cerr y retorna 0.0 como estado de error controlado.
double ObtenerUsoCPU();

#endif // CHUSPAPULSE_CPU_CPU_USAGE_HPP
