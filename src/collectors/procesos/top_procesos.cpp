#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "top_procesos.hpp"
#include "utils/logging/logger.hpp"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace chuspapulse::collectors::procesos {
namespace {

using chuspapulse::utils::logging::Logger;

struct MuestraProceso {
    std::string nombre;
    std::uint64_t tiempoCpu100ns{};
    std::uint64_t memoriaBytes{};
};

std::uint64_t contarFileTime(const FILETIME& tiempo) {
    ULARGE_INTEGER valor{};
    valor.LowPart = tiempo.dwLowDateTime;
    valor.HighPart = tiempo.dwHighDateTime;
    return valor.QuadPart;
}

std::unordered_map<std::int32_t, MuestraProceso> capturarProcesos() {
    std::unordered_map<std::int32_t, MuestraProceso> muestras;
    std::vector<DWORD> ids(1024);
    DWORD bytesNecesarios = 0;
    if (!EnumProcesses(ids.data(),
                       static_cast<DWORD>(ids.size() * sizeof(DWORD)),
                       &bytesNecesarios)) {
        Logger::instancia().warn(
            "top_procesos: No se pudo enumerar los procesos de Windows");
        return muestras;
    }
    while (bytesNecesarios >= ids.size() * sizeof(DWORD)) {
        ids.resize(ids.size() * 2);
        if (!EnumProcesses(ids.data(),
                           static_cast<DWORD>(ids.size() * sizeof(DWORD)),
                           &bytesNecesarios)) {
            Logger::instancia().warn(
                "top_procesos: No se pudo enumerar los procesos de Windows");
            return muestras;
        }
    }
    ids.resize(bytesNecesarios / sizeof(DWORD));

    for (DWORD id : ids) {
        if (id == 0) {
            continue;
        }
        HANDLE proceso = OpenProcess(
            PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, id);
        if (proceso == nullptr) {
            continue;
        }

        FILETIME creacion{}, salida{}, kernel{}, usuario{};
        PROCESS_MEMORY_COUNTERS_EX memoria{};
        memoria.cb = sizeof(memoria);
        const BOOL tiemposOk = GetProcessTimes(
            proceso, &creacion, &salida, &kernel, &usuario);
        const BOOL memoriaOk = GetProcessMemoryInfo(
            proceso, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memoria),
            sizeof(memoria));
        char nombre[MAX_PATH]{};
        if (GetModuleBaseNameA(proceso, nullptr, nombre, MAX_PATH) == 0) {
            std::snprintf(nombre, sizeof(nombre), "%lu",
                          static_cast<unsigned long>(id));
        }
        CloseHandle(proceso);

        if (!tiemposOk) {
            continue;
        }

        MuestraProceso muestra;
        muestra.nombre = nombre;
        muestra.tiempoCpu100ns = contarFileTime(kernel) + contarFileTime(usuario);
        if (memoriaOk) {
            muestra.memoriaBytes = memoria.WorkingSetSize;
        }
        muestras.emplace(static_cast<std::int32_t>(id), std::move(muestra));
    }
    return muestras;
}

}  // namespace

std::vector<ProcesoInfo> getTopProcesos(int n, int intervalo_ms) {
    if (n <= 0) {
        return {};
    }

    const auto primera = capturarProcesos();
    if (intervalo_ms > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(intervalo_ms));
    }
    const auto segunda = capturarProcesos();

    MEMORYSTATUSEX estadoMemoria{};
    estadoMemoria.dwLength = sizeof(estadoMemoria);
    const std::uint64_t memoriaTotal = GlobalMemoryStatusEx(&estadoMemoria)
        ? estadoMemoria.ullTotalPhys
        : 1;
    const double duracion100ns = static_cast<double>(intervalo_ms) * 10000.0;

    std::vector<ProcesoInfo> resultado;
    resultado.reserve(segunda.size());
    for (const auto& [pid, actual] : segunda) {
        const auto previo = primera.find(pid);
        if (previo == primera.end() ||
            actual.tiempoCpu100ns < previo->second.tiempoCpu100ns) {
            continue;
        }

        ProcesoInfo info;
        info.pid = pid;
        info.nombre = actual.nombre;
        info.memoria_rss_bytes = actual.memoriaBytes;
        if (duracion100ns > 0.0) {
            const auto delta = actual.tiempoCpu100ns - previo->second.tiempoCpu100ns;
            info.cpu_porcentaje = static_cast<double>(delta) / duracion100ns * 100.0;
        }
        resultado.push_back(std::move(info));
    }

    const auto usoCombinado = [memoriaTotal](const ProcesoInfo& proceso) {
        const double memoriaPct = static_cast<double>(proceso.memoria_rss_bytes) /
                                  static_cast<double>(memoriaTotal) * 100.0;
        return proceso.cpu_porcentaje + memoriaPct;
    };
    std::sort(resultado.begin(), resultado.end(),
              [&usoCombinado](const ProcesoInfo& a, const ProcesoInfo& b) {
                  return usoCombinado(a) > usoCombinado(b);
              });
    if (static_cast<int>(resultado.size()) > n) {
        resultado.resize(static_cast<std::size_t>(n));
    }
    return resultado;
}

}  // namespace chuspapulse::collectors::procesos

#else

#include "top_procesos.hpp"

#include "../memory/ram_usage.hpp"
#include "utils/logging/logger.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <chrono>
#include <cstdint>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <unordered_map>

namespace chuspapulse::collectors::procesos {

namespace {

using chuspapulse::utils::logging::Logger;

/// @brief Ticks de CPU por segundo configurados en el kernel (HZ).
/// sysconf(_SC_CLK_TCK) es la forma portable de obtenerlo en lugar de
/// asumir 100, que es el valor usual pero no garantizado en todas las
/// arquitecturas.
long ticksPorSegundo() {
    long valor = sysconf(_SC_CLK_TCK);
    return (valor > 0) ? valor : 100;
}

/// @brief Contadores de tiempo de CPU de un proceso individual, leidos
///        desde /proc/[pid]/stat.
struct StatProceso {
    int32_t pid{};
    std::string nombre;
    uint64_t utime{};
    uint64_t stime{};
};

/// @brief Lee y parsea /proc/[pid]/stat para un PID dado.
///
/// El campo "comm" (nombre del ejecutable) viene entre parentesis y puede
/// contener espacios o parentesis internos, por lo que se busca el ULTIMO
/// ')' en la linea para delimitarlo correctamente antes de parsear los
/// campos numericos que le siguen.
///
/// @param pid PID del proceso a leer.
/// @param out Estructura de salida con los valores leidos.
/// @return true si la lectura y el parseo fueron exitosos, false si el
///         proceso ya no existe o el archivo no tiene el formato esperado
///         (se trata como un caso esperado, no como un error fatal).
bool leerStatProceso(int32_t pid, StatProceso& out) {
    const std::string ruta = "/proc/" + std::to_string(pid) + "/stat";
    std::ifstream archivo(ruta);

    // El proceso pudo haber terminado entre el listado del directorio y
    // esta lectura: no es un error, simplemente se omite.
    if (!archivo.is_open()) {
        Logger::instancia().debug(
            "top_procesos: No se pudo abrir " + ruta);
        return false;
    }

    std::string linea;
    if (!std::getline(archivo, linea)) {
        Logger::instancia().warn(
            "top_procesos: Error de lectura en " + ruta);
        return false;
    }

    const std::size_t inicio_nombre = linea.find('(');
    const std::size_t fin_nombre    = linea.rfind(')');

    if (inicio_nombre == std::string::npos ||
        fin_nombre == std::string::npos ||
        fin_nombre <= inicio_nombre) {
        Logger::instancia().warn(
            "top_procesos: Formato de nombre invalido en " + ruta);
        return false;
    }

    out.pid    = pid;
    out.nombre = linea.substr(inicio_nombre + 1, fin_nombre - inicio_nombre - 1);

    // Despues del nombre vienen los campos separados por espacio:
    // state(3) ppid(4) ... utime(14) stime(15) ...
    // Como ya consumimos pid y comm, el resto empieza en el campo "state".
    std::istringstream resto(linea.substr(fin_nombre + 1));

    std::string campo;
    // Campo 3: state
    if (!(resto >> campo)) {
        Logger::instancia().warn(
            "top_procesos: Campos incompletos en " + ruta);
        return false;
    }

    // Campos 4 a 13 (10 campos) se descartan: ppid, pgrp, session, tty_nr,
    // tpgid, flags, minflt, cminflt, majflt, cmajflt.
    for (int i = 0; i < 10; ++i) {
        if (!(resto >> campo)) {
            Logger::instancia().warn(
                "top_procesos: Campos incompletos en " + ruta);
            return false;
        }
    }

    // Campo 14: utime, campo 15: stime
    if (!(resto >> out.utime)) {
        Logger::instancia().warn(
            "top_procesos: Valor utime invalido en " + ruta);
        return false;
    }
    if (!(resto >> out.stime)) {
        Logger::instancia().warn(
            "top_procesos: Valor stime invalido en " + ruta);
        return false;
    }

    return true;
}

/// @brief Lee VmRSS desde /proc/[pid]/status, en bytes.
///
/// @param pid PID del proceso a leer.
/// @param out_rss_bytes Salida con el valor de VmRSS convertido a bytes.
/// @return true si se encontro y parseo VmRSS correctamente, false si el
///         proceso ya no existe o el campo no esta presente.
bool leerMemoriaProceso(int32_t pid, uint64_t& out_rss_bytes) {
    const std::string ruta = "/proc/" + std::to_string(pid) + "/status";
    std::ifstream archivo(ruta);

    if (!archivo.is_open()) {
        Logger::instancia().debug(
            "top_procesos: No se pudo abrir " + ruta);
        return false;
    }

    std::string linea;
    while (std::getline(archivo, linea)) {
        if (linea.rfind("VmRSS:", 0) == 0) {
            std::istringstream iss(linea.substr(6));
            uint64_t valor_kb = 0;
            if (!(iss >> valor_kb)) {
                Logger::instancia().warn(
                    "top_procesos: Valor VmRSS invalido en " + ruta);
                return false;
            }
            out_rss_bytes = valor_kb * 1024ULL;
            return true;
        }
    }

    if (archivo.bad() || !archivo.eof()) {
        Logger::instancia().warn(
            "top_procesos: Error de lectura en " + ruta);
        return false;
    }

    // Algunos procesos (p. ej. kernel threads o procesos a punto de morir)
    // pueden no tener VmRSS; se trata como 0 en lugar de error.
    out_rss_bytes = 0;
    return true;
}

/// @brief Lista los PIDs activos iterando los directorios numericos de
///        /proc.
///
/// @return Vector de PIDs encontrados. Vector vacio si /proc no puede
///         abrirse (no deberia ocurrir en un sistema Linux normal, pero
///         se maneja con gracia en lugar de lanzar excepcion).
std::vector<int32_t> listarPids() {
    std::vector<int32_t> pids;

    DIR* dir = opendir("/proc");
    if (dir == nullptr) {
        const int error = errno;
        Logger::instancia().warn(
            std::string("top_procesos: No se pudo abrir /proc: ") +
            std::strerror(error));
        return pids;
    }

    struct dirent* entrada;
    while (true) {
        errno = 0;
        entrada = readdir(dir);
        if (entrada == nullptr) {
            const int error = errno;
            if (error != 0) {
                Logger::instancia().warn(
                    std::string("top_procesos: Error al leer /proc: ") +
                    std::strerror(error));
            }
            break;
        }
        const std::string nombre = entrada->d_name;

        if (nombre.empty() ||
            !std::all_of(nombre.begin(), nombre.end(),
                         [](unsigned char c) { return std::isdigit(c); })) {
            continue;
        }

        try {
            pids.push_back(static_cast<int32_t>(std::stol(nombre)));
        } catch (const std::exception&) {
            // PID con formato inesperado (no deberia pasar tras el filtro
            // de isdigit, pero se ignora por seguridad en vez de fallar).
            continue;
        }
    }

    closedir(dir);
    return pids;
}

} // namespace

std::vector<ProcesoInfo> getTopProcesos(int n, int intervalo_ms) {
    if (n <= 0) {
        return {};
    }

    const long hz = ticksPorSegundo();

    // -------------------------------------------------------------------
    // Primera lectura
    // -------------------------------------------------------------------
    std::vector<int32_t> pids = listarPids();

    std::unordered_map<int32_t, StatProceso> primera_lectura;
    primera_lectura.reserve(pids.size());

    for (int32_t pid : pids) {
        StatProceso stat;
        // Si el proceso ya no existe (termino justo despues del listado
        // del directorio), simplemente se omite: no es un error.
        if (leerStatProceso(pid, stat)) {
            primera_lectura.emplace(pid, std::move(stat));
        }
    }

    // -------------------------------------------------------------------
    // Esperar el intervalo configurado para poder calcular el delta
    // -------------------------------------------------------------------
    std::this_thread::sleep_for(std::chrono::milliseconds(intervalo_ms));

    // -------------------------------------------------------------------
    // Segunda lectura: reutilizamos la lista de PIDs original, pero
    // toleramos que algunos hayan desaparecido entre ambas lecturas.
    // -------------------------------------------------------------------
    std::vector<ProcesoInfo> resultado;
    resultado.reserve(primera_lectura.size());

    // Memoria total del sistema, usada para normalizar RSS a porcentaje.
    // Si no se puede leer, se usa 1 para evitar division por cero; en ese
    // caso memoria_pct quedara en 0 para todos los procesos, pero el CPU
    // seguira siendo valido.
    uint64_t memoria_total_bytes = 1;
    try {
        memoria_total_bytes = chuspapulse::collectors::memory::getRamUsage().total;
        if (memoria_total_bytes == 0) {
            Logger::instancia().warn(
                "top_procesos: Memoria total del sistema no disponible");
            memoria_total_bytes = 1;
        }
    } catch (const std::exception& error) {
        Logger::instancia().warn(
            std::string("top_procesos: Error al obtener memoria total: ") +
            error.what());
        memoria_total_bytes = 1;
    }

    // Intervalo real transcurrido en segundos, para normalizar el delta de
    // ticks de CPU a un porcentaje independiente del intervalo elegido.
    const double intervalo_segundos =
        static_cast<double>(intervalo_ms) / 1000.0;

    for (int32_t pid : pids) {
        auto it_previo = primera_lectura.find(pid);
        if (it_previo == primera_lectura.end()) {
            // No se pudo leer en la primera pasada: se omite.
            continue;
        }

        StatProceso segunda;
        // El proceso pudo haber terminado entre la primera y la segunda
        // lectura (condicion de carrera esperada al iterar /proc): se
        // omite en silencio en lugar de fallar.
        if (!leerStatProceso(pid, segunda)) {
            continue;
        }

        const StatProceso& primera = it_previo->second;

        // Los contadores de ticks son monotonicos crecientes; si el delta
        // es negativo (p. ej. el PID fue reciclado por otro proceso entre
        // lecturas), se descarta esa muestra en lugar de reportar un valor
        // negativo enganoso.
        if (segunda.utime < primera.utime || segunda.stime < primera.stime) {
            continue;
        }

        const uint64_t delta_ticks =
            (segunda.utime - primera.utime) + (segunda.stime - primera.stime);

        double cpu_pct = 0.0;
        if (intervalo_segundos > 0.0 && hz > 0) {
            cpu_pct = (static_cast<double>(delta_ticks) / static_cast<double>(hz))
                      / intervalo_segundos * 100.0;
        }

        uint64_t memoria_rss_bytes = 0;
        // Si el proceso desaparecio justo antes de leer su memoria, se usa
        // 0 en lugar de descartar la muestra de CPU ya calculada.
        leerMemoriaProceso(pid, memoria_rss_bytes);

        ProcesoInfo info;
        info.pid               = pid;
        info.nombre            = segunda.nombre;
        info.cpu_porcentaje    = cpu_pct;
        info.memoria_rss_bytes = memoria_rss_bytes;

        resultado.push_back(std::move(info));
    }

    // -------------------------------------------------------------------
    // Ordenar por uso combinado de CPU + memoria (normalizada a
    // porcentaje del total del sistema) y devolver los primeros N.
    // -------------------------------------------------------------------
    auto usoCombinado = [memoria_total_bytes](const ProcesoInfo& p) {
        const double memoria_pct =
            (static_cast<double>(p.memoria_rss_bytes) /
             static_cast<double>(memoria_total_bytes)) * 100.0;
        return p.cpu_porcentaje + memoria_pct;
    };

    std::sort(resultado.begin(), resultado.end(),
              [&usoCombinado](const ProcesoInfo& a, const ProcesoInfo& b) {
                  return usoCombinado(a) > usoCombinado(b);
              });

    if (static_cast<int>(resultado.size()) > n) {
        resultado.resize(static_cast<std::size_t>(n));
    }

    return resultado;
}

} // namespace chuspapulse::collectors::procesos

#endif  // _WIN32
