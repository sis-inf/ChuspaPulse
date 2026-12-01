#include "collector_registry.hpp"

#include "platform/linux/collector_cpu.hpp"
#include "collectors/memory/ram_usage.hpp"
#include "collectors/bateria/bateria_collector.hpp"
#include "collectors/disk/disk_usage.h"
#include "collectors/network/net_usage.h"
#include "collectors/procesos/collector_procesos.hpp"
#include "collectors/loadavg/collector_loadavg.hpp"
#include "collectors/uptime/collector_uptime.hpp"
#include "collectors/temperatura/collector_temperatura.hpp"

namespace chuspapulse::collectors {

std::vector<std::shared_ptr<ICollector>> crearRegistroColectores(
    const chuspapulse::config::MonitorConfig& monitor) {
    std::vector<std::shared_ptr<ICollector>> colectores;

    // Si CPU, RAM y disco estan habilitados, se mantiene el conjunto completo.
    const bool usar_todos = monitor.cpu && monitor.ram && monitor.disk;

    if (monitor.cpu || usar_todos) {
        colectores.push_back(std::make_shared<CollectorCPU>());
    }
    if (monitor.ram || usar_todos) {
        colectores.push_back(std::make_shared<memory::CollectorMemory>());
    }

    // La CLI aun no tiene un flag dedicado para bateria.
    colectores.push_back(std::make_shared<bateria::CollectorBateria>());

    if (monitor.disk || usar_todos) {
        colectores.push_back(std::make_shared<disk::DiskCollector>());
    }

    // La CLI aun no tiene un flag dedicado para red.
    colectores.push_back(std::make_shared<network::NetworkCollector>());
    colectores.push_back(std::make_shared<CollectorProcesos>());
    colectores.push_back(std::make_shared<CollectorLoadAvg>());
    colectores.push_back(std::make_shared<CollectorUptime>());
    colectores.push_back(std::make_shared<CollectorTemperatura>());

    return colectores;
}

} // namespace chuspapulse::collectors
