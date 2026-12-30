#pragma once

#include "../icollector.hpp"

namespace chuspapulse::collectors {

/**
 * @brief Adapta las estadisticas de procesos a la interfaz ICollector.
 */
class CollectorProcesos : public ICollector {
public:
    std::string nombre() const override;
    std::vector<chuspapulse::core::Metrica> recolectar() override;
};

} // namespace chuspapulse::collectors
