#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "../../collectors/icollector.hpp"
#include "../../core/types.hpp"

namespace chuspapulse::collectors {

/**
 * @brief Colector de CPU para Linux.
 *
 * recolectar() no bloquea: guarda los contadores de la muestra anterior y
 * calcula el uso con el delta entre muestras consecutivas. La primera
 * muestra no tiene referencia previa y devuelve 0.
 *
 * No es seguro llamar a recolectar() desde varios hilos a la vez.
 */
class CollectorCPU : public ICollector {
public:
    /// @param rutaStat Archivo de contadores (por defecto "/proc/stat").
    explicit CollectorCPU(std::string rutaStat = "/proc/stat");

    std::string nombre() const override;
    std::vector<chuspapulse::core::Metrica> recolectar() override;

private:
    std::string rutaStat_;
    bool hayMuestraAnterior_ = false;
    std::uint64_t totalAnterior_ = 0;
    std::uint64_t ociosoAnterior_ = 0;
};

} // namespace chuspapulse::collectors
