#include "collector_loadavg.hpp"
#include "loadavg_collector.h"

#include <ctime>

namespace chuspapulse::collectors {

std::string CollectorLoadAvg::nombre() const {
    return "loadavg";
}

std::vector<chuspapulse::core::Metrica> CollectorLoadAvg::recolectar() {
    const ::LoadAvgInfo info = ::getLoadAverage();
    const auto timestamp = static_cast<std::int64_t>(std::time(nullptr));

    return {
        {"loadavg.1", static_cast<double>(info.load1), "carga", timestamp},
        {"loadavg.5", static_cast<double>(info.load5), "carga", timestamp},
        {"loadavg.15", static_cast<double>(info.load15), "carga", timestamp}
    };
}

} // namespace chuspapulse::collectors
