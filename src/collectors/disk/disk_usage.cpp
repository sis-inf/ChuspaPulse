#include "disk_usage.h"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif
#include "../error_recoleccion.hpp"
#include <cerrno>
#include <cstring>
#include <cstdint>
#include <string>
#include <ctime>

/// @brief Estructura que representa el uso de disco del sistema.
/// Todos los valores están expresados en bytes.
struct DiskUsage {
    uint64_t total{}; ///< Espacio total del sistema de archivos
    uint64_t usado{}; ///< Espacio actualmente utilizado
    uint64_t libre{}; ///< Espacio disponible para el usuario
};

/// @brief Obtiene las métricas de uso de disco usando statvfs.
/// Calcula: total = buf.f_blocks * buf.f_frsize,
///          free  = buf.f_bavail * buf.f_frsize,
///          used  = total - free.
/// @param ruta Ruta del punto de montaje a consultar (por defecto "/").
/// @return Estructura DiskUsage con total, usado y libre en bytes.
/// @throws chuspapulse::collectors::ErrorRecoleccion si statvfs falla,
/// incluyendo la ruta consultada y el código errno correspondiente.
DiskUsage getDiskUsage(
#ifdef _WIN32
    const std::string& ruta = ""
#else
    const std::string& ruta = "/"
#endif
) {
#ifdef _WIN32
    ULARGE_INTEGER espacioDisponible{};
    ULARGE_INTEGER espacioTotal{};
    ULARGE_INTEGER espacioLibreTotal{};

    const char* rutaConsulta = ruta.empty() ? nullptr : ruta.c_str();
    if (!GetDiskFreeSpaceExA(rutaConsulta, &espacioDisponible,
                             &espacioTotal, &espacioLibreTotal)) {
        const DWORD codigo = GetLastError();
        throw chuspapulse::collectors::ErrorRecoleccion(
            "Error al leer métricas de disco en la ruta '" + ruta +
            "': error de Windows " + std::to_string(codigo));
    }

    DiskUsage uso{};
    uso.total = static_cast<uint64_t>(espacioTotal.QuadPart);
    uso.libre = static_cast<uint64_t>(espacioDisponible.QuadPart);
    uso.usado = uso.total - uso.libre;
    return uso;
#else
    struct statvfs buf{};

    if (statvfs(ruta.c_str(), &buf) != 0) {
        const int codigo_errno = errno;

        throw chuspapulse::collectors::ErrorRecoleccion(
            "Error al leer métricas de disco en la ruta '" + ruta +
            "': " + std::strerror(codigo_errno) +
            " (errno: " + std::to_string(codigo_errno) + ")"
        );
    }

    DiskUsage uso{};
    uso.total = static_cast<uint64_t>(buf.f_blocks) * buf.f_frsize;
    uso.libre  = static_cast<uint64_t>(buf.f_bavail) * buf.f_frsize;
    uso.usado  = uso.total - uso.libre;

    return uso;
#endif
}
namespace chuspapulse::collectors::disk {

std::string DiskCollector::nombre() const {
    return "disk";
}

std::vector<chuspapulse::core::Metrica> DiskCollector::recolectar() {
    const DiskUsage uso = getDiskUsage();
    const std::int64_t ahora = static_cast<std::int64_t>(std::time(nullptr));

    return {
        {"disk.total", static_cast<double>(uso.total), "bytes", ahora},
        {"disk.used", static_cast<double>(uso.usado), "bytes", ahora},
        {"disk.free", static_cast<double>(uso.libre), "bytes", ahora},
    };
}

}  // namespace chuspapulse::collectors::disk
