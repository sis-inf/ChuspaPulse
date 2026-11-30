#pragma once

#include "../icollector.hpp"

namespace chuspapulse::collectors {

/**
 * @brief Adapta la lectura de temperatura a la interfaz ICollector.
 */
class CollectorTemperatura : public ICollector {
public:
    std::string nombre() const override;
    std::vector<chuspapulse::core::Metrica> recolectar() override;
};

} // namespace chuspapulse::collectors
