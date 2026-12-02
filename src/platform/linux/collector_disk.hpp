#pragma once
#ifndef CHUSPAPULSE_PLATFORM_LINUX_COLLECTOR_DISK_HPP
#define CHUSPAPULSE_PLATFORM_LINUX_COLLECTOR_DISK_HPP
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <stdexcept>
#include "../../collectors/icollector.hpp"
#include "../../core/types.hpp"

namespace chuspapulse::platform::linux_platform {

/**
 * @brief Collector que mide el espacio de disco en el sistema de archivos raíz.
 *
 * Usa la llamada al sistema statvfs(3) sobre el punto de montaje "/".
 * Devuelve las métricas disk.total_bytes, disk.used_bytes y disk.free_bytes,
 * todas expresadas en bytes.
 *
 * El cálculo de espacio usado se obtiene como:
 *   disk.used_bytes = disk.total_bytes - disk.free_bytes
 *
 * donde disk.free_bytes usa f_bavail (bloques disponibles para usuarios no
 * privilegiados), de modo que la suma used + free puede ser menor o igual
 * que total (la diferencia corresponde a bloques reservados para root).
 *
 * @note Esta clase lanza std::runtime_error si statvfs falla, a diferencia
 *       de CollectorDisk que usa ErrorRecoleccion. Esto permite integrarla
 *       con capas que capturen std::exception de forma genérica.
 */
class CollectorDiskLinux : public chuspapulse::collectors::ICollector {
public:
    /// @brief Tipo estándar C++17 de 64 bits sin signo para capacidades en bytes.
    using Bytes = std::uint64_t;

    /// @brief Identificador estándar del collector de disco en Linux.
    static inline constexpr std::string_view NOMBRE_COLLECTOR = "disk";

    /// @brief Punto de montaje raíz consultado por statvfs(3).
    static inline constexpr std::string_view PUNTO_MONTAJE_RAIZ = "/";

    /// @brief Nombres estandarizados de las métricas emitidas por este collector.
    static inline constexpr std::string_view METRICA_TOTAL_BYTES = "disk.total_bytes";
    static inline constexpr std::string_view METRICA_USED_BYTES  = "disk.used_bytes";
    static inline constexpr std::string_view METRICA_FREE_BYTES  = "disk.free_bytes";

    CollectorDiskLinux() = default;
    ~CollectorDiskLinux() override = default;

    CollectorDiskLinux(const CollectorDiskLinux&) = default;
    CollectorDiskLinux& operator=(const CollectorDiskLinux&) = default;
    CollectorDiskLinux(CollectorDiskLinux&&) noexcept = default;
    CollectorDiskLinux& operator=(CollectorDiskLinux&&) noexcept = default;

    /// @brief Retorna el nombre identificador de este collector.
    /// @return "disk"
    [[nodiscard]] std::string nombre() const override;

    /// @brief Recolecta las métricas de espacio de disco del sistema.
    /// @return Vector con disk.total_bytes, disk.used_bytes y disk.free_bytes.
    /// @throws std::runtime_error si statvfs("/", ...) falla.
    [[nodiscard]] std::vector<chuspapulse::core::Metrica> recolectar() override;
};

} // namespace chuspapulse::platform::linux_platform

#endif // CHUSPAPULSE_PLATFORM_LINUX_COLLECTOR_DISK_HPP
