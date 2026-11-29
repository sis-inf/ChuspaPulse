#ifndef CHUSPAPULSE_PLATFORM_LINUX_COLLECTOR_MEMORY_CPP
#define CHUSPAPULSE_PLATFORM_LINUX_COLLECTOR_MEMORY_CPP
#include "collector_memory.hpp"

#include <cstdint>
#include <fstream>
#include <string>
#include <ctime>
#include <string_view>
#include <vector>
#include <limits>
#include <sstream>

namespace chuspapulse::platform::linux_platform {

namespace {

constexpr std::string_view RUTA_MEMINFO          = "/proc/meminfo";
constexpr std::string_view CLAVE_MEM_TOTAL       = "MemTotal:";
constexpr std::string_view CLAVE_MEM_AVAILABLE   = "MemAvailable:";
constexpr std::string_view NOMBRE_COLLECTOR      = "memory";
constexpr std::string_view UNIDAD_BYTES          = "bytes";
constexpr std::string_view METRICA_TOTAL_BYTES   = "memory.total_bytes";
constexpr std::string_view METRICA_USED_BYTES    = "memory.used_bytes";
constexpr std::string_view METRICA_AVAIL_BYTES   = "memory.available_bytes";
constexpr std::uint64_t    KIB_A_BYTES           = 1024ULL;

}

std::string CollectorMemoryLinux::nombre() const {
    return std::string(NOMBRE_COLLECTOR);
}

std::vector<chuspapulse::core::Metrica> CollectorMemoryLinux::recolectar() {
    // /proc/meminfo tiene el formato:
    //   FieldName:   <valor> kB
    // Se leen línea por línea buscando MemTotal y MemAvailable.
    // Ambos campos están presentes en cualquier kernel Linux >= 3.14.

    std::ifstream file{std::string(RUTA_MEMINFO)};
    if (!file.is_open()) {
        throw chuspapulse::collectors::ErrorRecoleccion(
            "No se pudo abrir /proc/meminfo"
        );
    }

    std::int64_t memTotalKB     = -1;
    std::int64_t memAvailableKB = -1;

    std::string linea;
    while (std::getline(file, linea)) {
        std::istringstream iss(linea);
        std::string key;
        std::int64_t value = -1;

        if (!(iss >> key >> value) || value < 0) {
            continue;
        }

        if (key == CLAVE_MEM_TOTAL) {
            memTotalKB = value;
        } else if (key == CLAVE_MEM_AVAILABLE) {
            memAvailableKB = value;
        }

        // Salida temprana: ya tenemos los dos campos que necesitamos
        if (memTotalKB >= 0 && memAvailableKB >= 0) {
            break;
        }
    }

    if (memTotalKB < 0) {
        throw chuspapulse::collectors::ErrorRecoleccion(
            "No se encontró el campo MemTotal en /proc/meminfo"
        );
    }
    if (memAvailableKB < 0) {
        throw chuspapulse::collectors::ErrorRecoleccion(
            "No se encontró el campo MemAvailable en /proc/meminfo"
        );
    }

    constexpr std::uint64_t MAX_KIB =
        std::numeric_limits<std::uint64_t>::max() / KIB_A_BYTES;

    const auto totalKiBU64     = static_cast<std::uint64_t>(memTotalKB);
    const auto availableKiBU64 = static_cast<std::uint64_t>(memAvailableKB);

    if (totalKiBU64 > MAX_KIB || availableKiBU64 > MAX_KIB) {
        throw chuspapulse::collectors::ErrorRecoleccion(
            "Valor de memoria fuera de rango en /proc/meminfo"
        );
    }

    // Convertir de kB (KiB) a bytes utilizando tipos estándar de 64 bits sin signo
    const std::uint64_t totalBytesU64     = totalKiBU64 * KIB_A_BYTES;
    const std::uint64_t availableBytesU64 = availableKiBU64 * KIB_A_BYTES;

    // used = MemTotal - MemAvailable (acotado a 0 para evitar subdesbordamiento)
    const std::uint64_t usedBytesU64 =
        (totalBytesU64 >= availableBytesU64)
            ? (totalBytesU64 - availableBytesU64)
            : 0ULL;

    const double totalBytes     = static_cast<double>(totalBytesU64);
    const double availableBytes = static_cast<double>(availableBytesU64);
    const double usedBytes      = static_cast<double>(usedBytesU64);

    const std::int64_t ahora = static_cast<std::int64_t>(std::time(nullptr));

    std::vector<chuspapulse::core::Metrica> metricas;
    metricas.reserve(3);
    metricas.push_back({std::string(METRICA_TOTAL_BYTES), totalBytes,     std::string(UNIDAD_BYTES), ahora});
    metricas.push_back({std::string(METRICA_USED_BYTES),  usedBytes,      std::string(UNIDAD_BYTES), ahora});
    metricas.push_back({std::string(METRICA_AVAIL_BYTES), availableBytes, std::string(UNIDAD_BYTES), ahora});
    return metricas;
}

} // namespace chuspapulse::platform::linux_platform
#endif
