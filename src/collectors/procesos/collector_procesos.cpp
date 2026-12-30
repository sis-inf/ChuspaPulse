#include "collector_procesos.hpp"
#include "proc_collector.h"

#include <ctime>

namespace chuspapulse::collectors {

std::string CollectorProcesos::nombre() const {
    return "procesos";
}

std::vector<chuspapulse::core::Metrica> CollectorProcesos::recolectar() {
    const ProcInfo info = getProcInfo();
    const auto timestamp = static_cast<std::int64_t>(std::time(nullptr));

    return {
        {"procesos.running", static_cast<double>(info.running), "cantidad", timestamp},
        {"procesos.blocked", static_cast<double>(info.blocked), "cantidad", timestamp},
        {"procesos.total", static_cast<double>(info.total), "cantidad", timestamp}
    };
}

} // namespace chuspapulse::collectors
