#pragma once

#include "../icollector.hpp"

namespace chuspapulse::collectors {

/**
 * @brief Adapta el tiempo activo del sistema a la interfaz ICollector.
 */
class CollectorUptime : public ICollector {
public:
    std::string nombre() const override;
    std::vector<chuspapulse::core::Metrica> recolectar() override;
};

} // namespace chuspapulse::collectors
