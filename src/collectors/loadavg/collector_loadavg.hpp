#pragma once

#include "../icollector.hpp"

namespace chuspapulse::collectors {

/**
 * @brief Adapta los promedios de carga a la interfaz ICollector.
 */
class CollectorLoadAvg : public ICollector {
public:
    std::string nombre() const override;
    std::vector<chuspapulse::core::Metrica> recolectar() override;
};

} // namespace chuspapulse::collectors
