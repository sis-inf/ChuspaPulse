#pragma once

#include "config/config.hpp"
#include "collectors/icollector.hpp"

#include <memory>
#include <vector>

namespace chuspapulse::collectors {

/**
 * @brief Construye los colectores activos respetando la configuracion del monitor.
 *
 * CPU, RAM y disco dependen de MonitorConfig. Bateria, red, procesos,
 * carga promedio, uptime y temperatura conservan el comportamiento actual
 * y permanecen activos.
 *
 * @param monitor Configuracion del monitor proveniente de la CLI.
 * @return Colectores en el orden historico de ejecucion.
 */
std::vector<std::shared_ptr<ICollector>> crearRegistroColectores(
    const chuspapulse::config::MonitorConfig& monitor);

} // namespace chuspapulse::collectors
