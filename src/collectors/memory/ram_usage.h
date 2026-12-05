#pragma once

// Cabecera de compatibilidad: la implementacion robusta de la lectura de
// /proc/meminfo vive en ram_usage.hpp. Incluirla aqui garantiza que cualquier
// consumidor de este header use la version con manejo de errores.
#include "ram_usage.hpp"

#include <exception>
#include <iostream>
#include <string>

namespace chuspapulse::collectors::memory {

/**
 * @brief Obtiene las metricas de RAM sin propagar excepciones.
 *
 * Envuelve getRamUsage() y, si la apertura o lectura de /proc/meminfo falla,
 * registra un mensaje descriptivo en std::cerr y devuelve un RamInfo con los
 * campos en cero. De este modo la recoleccion nunca aborta el proceso.
 *
 * @param path Ruta al archivo de informacion de memoria.
 * @return RamInfo con los valores leidos, o ceros si la recoleccion falla.
 */
inline RamInfo getRamUsageSeguro(
    const std::string& path = "/proc/meminfo"
) noexcept {
    try {
        return getRamUsage(path);
    } catch (const std::exception& ex) {
        try {
            std::cerr << "[ram_usage] Fallo controlado al leer '"
                      << path << "': " << ex.what() << "\n";
        } catch (...) {
            std::cerr << "[ram_usage] Fallo controlado al leer memoria RAM.\n";
        }
        return RamInfo{};
    } catch (...) {
        std::cerr << "[ram_usage] Error desconocido controlado al leer memoria RAM.\n";
        return RamInfo{};
    }
}

} // namespace chuspapulse::collectors::memory
