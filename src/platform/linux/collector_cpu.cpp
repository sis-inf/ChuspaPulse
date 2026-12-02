#include "collector_cpu.hpp"
#include "../../collectors/error_recoleccion.hpp"

#include <cctype>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace chuspapulse::collectors {

namespace {

// Estructura interna para leer la primera linea de /proc/stat
struct CPUStat {
    std::uint64_t user = 0;
    std::uint64_t nice = 0;
    std::uint64_t system = 0;
    std::uint64_t idle = 0;
    std::uint64_t iowait = 0;
    std::uint64_t irq = 0;
    std::uint64_t softirq = 0;
    std::uint64_t steal = 0;
};

CPUStat leerCPU(const std::string& ruta) {
    std::ifstream file(ruta);

    if (!file.is_open()) {
        throw ErrorRecoleccion("No se pudo abrir " + ruta);
    }

    std::string line;
    std::getline(file, line);

    std::istringstream ss(line);

    std::string cpu;
    CPUStat stat;

    ss >> cpu >> stat.user >> stat.nice >> stat.system
       >> stat.idle >> stat.iowait >> stat.irq
       >> stat.softirq >> stat.steal;

    return stat;
}

std::uint64_t totalDe(const CPUStat& s) {
    return s.user + s.nice + s.system + s.idle +
           s.iowait + s.irq + s.softirq + s.steal;
}

std::uint64_t ociosoDe(const CPUStat& s) {
    return s.idle + s.iowait;
}

int contarCores(const std::string& ruta) {
    std::ifstream file(ruta);

    if (!file.is_open()) {
        throw ErrorRecoleccion("No se pudo abrir " + ruta);
    }

    std::string line;
    int cores = 0;

    while (std::getline(file, line)) {
        if (line.size() > 3 && line.rfind("cpu", 0) == 0 &&
            std::isdigit(static_cast<unsigned char>(line[3]))) {
            cores++;
        }
    }

    return cores;
}

} // namespace

CollectorCPU::CollectorCPU(std::string rutaStat)
    : rutaStat_(std::move(rutaStat)) {}

// Nombre del collector
std::string CollectorCPU::nombre() const {
    return "cpu";
}

std::vector<chuspapulse::core::Metrica> CollectorCPU::recolectar() {
    const CPUStat actual = leerCPU(rutaStat_);
    const int cores = contarCores(rutaStat_);

    const std::uint64_t total = totalDe(actual);
    const std::uint64_t ocioso = ociosoDe(actual);

    // Sin muestra previa, o con contadores que retroceden, el uso es 0.
    double usage = 0.0;
    if (hayMuestraAnterior_ && total > totalAnterior_ &&
        ocioso >= ociosoAnterior_) {
        const std::uint64_t totalDelta = total - totalAnterior_;
        const std::uint64_t idleDelta = ocioso - ociosoAnterior_;
        // El delta ocioso nunca debe superar el total: evita desbordar la resta.
        if (idleDelta <= totalDelta) {
            usage = 100.0 * (1.0 - static_cast<double>(idleDelta) /
                                   static_cast<double>(totalDelta));
        }
    }

    hayMuestraAnterior_ = true;
    totalAnterior_ = total;
    ociosoAnterior_ = ocioso;

    const auto timestamp = static_cast<std::int64_t>(std::time(nullptr));

    if (usage < 0)   usage = 0;
    if (usage > 100) usage = 100;

    return {
        chuspapulse::core::Metrica{"cpu.usage", usage, "porcentaje", timestamp},
        chuspapulse::core::Metrica{"cpu.cores", static_cast<double>(cores), "cantidad", timestamp}
    };
}

} // namespace chuspapulse::collectors
