#include "collector_temperatura.hpp"
#include "temp_collector.h"

#include <ctime>

namespace chuspapulse::collectors {

std::string CollectorTemperatura::nombre() const {
    return "temperatura";
}

std::vector<chuspapulse::core::Metrica> CollectorTemperatura::recolectar() {
    const ::collectors::TempInfo info = ::collectors::getTempInfo();
    if (!info.disponible) {
        return {};
    }

    const auto timestamp = static_cast<std::int64_t>(std::time(nullptr));
    return {
        {"temperatura.cpu", static_cast<double>(info.cpu_celsius), "celsius", timestamp}
    };
}

} // namespace chuspapulse::collectors
