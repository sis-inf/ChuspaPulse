#include "collector_uptime.hpp"
#include "uptime_collector.h"

#include <ctime>

namespace chuspapulse::collectors {

std::string CollectorUptime::nombre() const {
    return "uptime";
}

std::vector<chuspapulse::core::Metrica> CollectorUptime::recolectar() {
    const ::UptimeInfo info = ::getUptime();
    const auto timestamp = static_cast<std::int64_t>(std::time(nullptr));

    return {
        {"uptime.seconds", static_cast<double>(info.total_seconds), "segundos", timestamp}
    };
}

} // namespace chuspapulse::collectors
