#include <algorithm>
#include <iostream>
#include <memory>
#include <thread>
#include <chrono>
#include <atomic>
#include <vector>
#include <ctime>
#include <cstddef>
#include <exception>
#include <functional>
#include <string>
#include <utility>

// httplib
#include <httplib.h>
#include <nlohmann/json.hpp>

// Procesos
#include "collectors/procesos/top_procesos.hpp"

// ============================================
// GET /processes/top
// ============================================

namespace chuspapulse::http {

/**
 * @brief Fuente de procesos usada por GET /processes/top.
 *
 * Recibe el limite ya validado (1 a 100) y devuelve hasta esa cantidad de
 * procesos ordenados de mayor a menor uso combinado de CPU y memoria.
 */
using ObtenedorProcesos = std::function<
    std::vector<chuspapulse::collectors::procesos::ProcesoInfo>(int)>;

namespace {

/// Limite por defecto y maximo admitido para el parametro `limit`.
constexpr int kLimiteDefecto = 10;
constexpr int kLimiteMaximo  = 100;

/// Convierte el texto completo a entero positivo; falla si esta vacio o si
/// contiene cualquier caracter que no sea un digito. No se aceptan espacios,
/// signos ni sufijos como los que toleraria `std::stoll`.
bool leerEntero(const std::string& texto, long long& valor)
{
    if (texto.empty()) {
        return false;
    }

    long long resultado = 0;
    for (const unsigned char c : texto) {
        if (c < '0' || c > '9') {
            return false;
        }
        resultado = resultado * 10 + static_cast<long long>(c - '0');
        // El maximo valido es 100; este tope evita desbordar con entradas
        // absurdamente largas sin cambiar el resultado de la validacion.
        if (resultado > 1000000) {
            return false;
        }
    }

    valor = resultado;
    return true;
}

void responderError(httplib::Response& res, int status, const std::string& mensaje)
{
    res.status = status;
    res.set_content(nlohmann::json{{"error", mensaje}}.dump(), "application/json");
}

} // namespace

/**
 * @brief Serializa una lista de procesos con la forma documentada en el
 *        OpenAPI: `{"processes":[{"pid","nombre","cpu","memoria"}]}`.
 *
 * `cpu` es el porcentaje aproximado de uso y `memoria` la memoria residente
 * (RSS) en bytes.
 */
std::string serializarProcesosTop(
    const std::vector<chuspapulse::collectors::procesos::ProcesoInfo>& procesos)
{
    nlohmann::json lista = nlohmann::json::array();

    for (const auto& proceso : procesos) {
        lista.push_back({
            {"pid", proceso.pid},
            {"nombre", proceso.nombre},
            {"cpu", proceso.cpu_porcentaje},
            {"memoria", proceso.memoria_rss_bytes},
        });
    }

    return nlohmann::json{{"processes", lista}}.dump();
}

/**
 * @brief Registra el endpoint GET /processes/top.
 *
 * Parametro opcional `limit`: entero entre 1 y 100 (por defecto 10).
 * Cualquier otro parametro de la query se rechaza con 400.
 */
void registrarProcessesTop(
    httplib::Server& servidor,
    ObtenedorProcesos obtener = [](int limite) {
        return chuspapulse::collectors::procesos::getTopProcesos(limite);
    })
{
    servidor.Get("/processes/top",
        [obtener = std::move(obtener)](
            const httplib::Request& req,
            httplib::Response& res)
    {
        // Solo se admite `limit`; cualquier otro parametro se rechaza para no
        // dar por validas peticiones que el cliente cree filtradas.
        for (const auto& parametro : req.params) {
            if (parametro.first != "limit") {
                responderError(res, 400,
                    "parametro no soportado: solo se admite limit");
                return;
            }
        }

        int limite = kLimiteDefecto;

        if (req.has_param("limit")) {
            long long valor = 0;
            if (!leerEntero(req.get_param_value("limit"), valor) ||
                valor < 1 || valor > kLimiteMaximo) {
                responderError(res, 400,
                    "parametro invalido: limit debe ser un entero entre 1 y 100");
                return;
            }
            limite = static_cast<int>(valor);
        }

        try {
            const auto procesos = obtener(limite);
            res.status = 200;
            res.set_content(serializarProcesosTop(procesos), "application/json");
        }
        catch (const std::exception&) {
            responderError(res, 500, "error interno");
        }
        catch (...) {
            responderError(res, 500, "error interno");
        }
    });
}

} // namespace chuspapulse::http

// La prueba de integracion del endpoint compila este archivo con
// CHUSPAPULSE_PROCESSES_TEST para enlazar unicamente el handler.
#ifndef CHUSPAPULSE_PROCESSES_TEST

#include "http/handler_alerts.hpp"
#include "alertas/gestor_alertas.hpp"

// Config
#include "config/config.hpp"
#include "core/version.hpp"

// Logger
#include "utils/logging/logger.hpp"

// Storage
#include "storage/schema.hpp"
#include "storage/storage.hpp"

// Collectors
#include "collectors/memory/ram_usage.hpp"
#include "collectors/collector_registry.hpp"

// Sampler
#include "sampler/sampler.hpp"

// Formatters (OFICIALES del proyecto)
#include "formatters/formatter_json.hpp"
#include "formatters/formatter_csv.hpp"
#include "formatters/formatter_prometheus.hpp"
#include "formatters/formatter_text.hpp"

// HTTP handlers
#include "http/handler_config.hpp"
#include "http/handler_health.hpp"
#include "http/handler_history.hpp"
#include "http/handler_alerts_history.hpp"
#include "http/handler_metrics.hpp"
#include "http/handler_prometheus.hpp"
#include "http/handler_version.hpp"

// CLI
#include "cli/arg_parser.h"

// Core types
#include "core/types.hpp"
#include "core/version.hpp"

// Signal handler
extern std::atomic<bool> isRunning;
void setupSignalHandler();
bool consume_reload_request();
// ============================================
// NUEVO: Funcion helper para modo once
// ============================================

/**
 * @brief Ejecuta una sola coleccion de metricas y las imprime a stdout.
 *
 * Usa los formatters OFICIALES del proyecto (JSON, CSV, Prometheus).
 */
static int run_once_mode(
    const std::vector<std::shared_ptr<chuspapulse::collectors::ICollector>>& collectors,
    const std::string& format)
{
    using chuspapulse::utils::logging::Logger;
    auto& log = Logger::instancia();

    log.info("Modo once: ejecutando coleccion unica...");

    // 1. COLECCIONAR: ejecutar cada collector una sola vez
    std::vector<std::vector<chuspapulse::core::Metrica>> all_metrics;
    for (const auto& collector : collectors)
    {
        auto metrics = collector->recolectarSeguro();
        all_metrics.push_back(std::move(metrics));
    }

    // 2. CONSTRUIR SNAPSHOT
    chuspapulse::core::Snapshot snapshot;
    snapshot.timestamp = std::time(nullptr);
    for (const auto& metrics : all_metrics)
    {
        for (const auto& m : metrics)
        {
            snapshot.metricas.push_back(m);
        }
    }

    // 3. FORMATEAR con los formatters OFICIALES
std::unique_ptr<chuspapulse::formatters::IFormatter> formatter;

if (format == "json")
{
    formatter = std::make_unique<chuspapulse::formatters::FormatterJSON>();
}
else if (format == "csv")
{
    formatter = std::make_unique<chuspapulse::formatters::FormatterCSV>();
}
else if (format == "prometheus")
{
    formatter = std::make_unique<chuspapulse::formatters::FormatterPrometheus>();
}
else if (format == "text")
{
    formatter = std::make_unique<chuspapulse::formatters::FormatterText>();
}

// Validación explícita del formato recibido por CLI
if (!formatter)
{
    std::cerr << "[chuspapulse] Formato no soportado: "
              << format
              << "\n";

    return 1;
}

std::string output = formatter->formatear(snapshot);

    // 4. IMPRIMIR a stdout
    std::cout << output;
    if (!output.empty() && output.back() != '\n')
    {
        std::cout << "\n";
    }

    log.info("Modo once: completado. Saliendo con codigo 0.");
    return 0;
}

/**
 * @brief Convierte el Snapshot del sampler (lista de métricas) al
 *        MetricSnapshot que evalúa GestorAlertas.
 *
 * CPU llega en porcentaje. Disco y RAM llegan en bytes, así que se
 * convierten a porcentaje para poder compararlos con los umbrales.
 */
static chuspapulse::MetricSnapshot construirMetricSnapshot(
    const chuspapulse::core::Snapshot& snap)
{
    chuspapulse::MetricSnapshot ms;

    double discoUsado = 0.0;
    double discoTotal = 0.0;

    for (const auto& m : snap.metricas) {
        if (m.nombre == "cpu.usage") {
            ms.cpu = m.valor;
        } else if (m.nombre == "disk.used") {
            discoUsado = m.valor;
        } else if (m.nombre == "disk.total") {
            discoTotal = m.valor;
        }
    }

    if (discoTotal > 0.0) {
        ms.disk = discoUsado / discoTotal * 100.0;
    }

    // La métrica "memory.used" no trae el total, así que se consulta aparte.
    try {
        const auto ram = chuspapulse::collectors::memory::getRamUsage();
        if (ram.total > 0) {
            ms.ram = static_cast<double>(ram.used) /
                     static_cast<double>(ram.total) * 100.0;
        }
    } catch (const std::exception&) {
        // Si no se puede leer la RAM, queda en 0 y no dispara alerta.
    }

    return ms;
}

// ============================================
// MAIN
// ============================================

int main(int argc, char* argv[]) {
    // -------------------------------------------------------------------------
    // 1. Parsear argumentos CLI
    // -------------------------------------------------------------------------
    chuspapulse::cli::CliOptions cli_opts;
    const auto resultado_cli =
    chuspapulse::cli::analizar_argumentos(argc, argv, cli_opts);

    if (resultado_cli == chuspapulse::cli::ResultadoParseo::AyudaMostrada) {
        return 0;
    }
    if (resultado_cli == chuspapulse::cli::ResultadoParseo::Error) {
        return 1;
    }

    // --config ya fue validado por parse_arguments
    std::string config_path = cli_opts.config_path;

    // -------------------------------------------------------------------------
    // 2. Cargar configuracion
    // -------------------------------------------------------------------------
    chuspapulse::config::Config cfg;
    try {
        cfg = chuspapulse::config::cargar(config_path);
    } catch (const chuspapulse::config::ErrorConfig& e) {
        std::cerr << "[chuspapulse] Error al cargar configuracion: " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "[chuspapulse] Error inesperado al cargar configuracion: " << e.what() << "\n";
        return 1;
    }

    // -------------------------------------------------------------------------
    // 3. Configurar logger
    // -------------------------------------------------------------------------
    using chuspapulse::utils::logging::LogLevel;
    using chuspapulse::utils::logging::Logger;

    auto& log = Logger::instancia();
    if      (cfg.nivel_log == "debug") log.setMinLevel(LogLevel::DEBUG);
    else if (cfg.nivel_log == "warn")  log.setMinLevel(LogLevel::WARN);
    else if (cfg.nivel_log == "error") log.setMinLevel(LogLevel::ERROR);
    else                               log.setMinLevel(LogLevel::INFO);

    log.info("chuspapulse v" + chuspapulse::APP_VERSION + " iniciando");

    // -------------------------------------------------------------------------
    // 4. Collectors (comun para modo once Y modo daemon)
    // -------------------------------------------------------------------------
    auto collectors = chuspapulse::collectors::crearRegistroColectores(cli_opts.monitor);

    // Filtrar los colectores cuando --metrics se especifica explícitamente.
    if (cli_opts.metrics_cli)
    {
        collectors.erase(
            std::remove_if(
                collectors.begin(),
                collectors.end(),
                [&cli_opts](const auto& collector)
                {
                    const std::string& nombre = collector->nombre();

                    if (nombre == "cpu")
                        return !cli_opts.monitor.cpu;
                    if (nombre == "memory")
                        return !cli_opts.monitor.ram;
                    if (nombre == "disk")
                        return !cli_opts.monitor.disk;
                    if (nombre == "bateria")
                        return !cli_opts.monitor.bateria;
                    if (nombre == "network")
                        return !cli_opts.monitor.network;
                    if (nombre == "procesos")
                        return !cli_opts.monitor.procesos;
                    if (nombre == "loadavg")
                        return !cli_opts.monitor.loadavg;
                    if (nombre == "uptime")
                        return !cli_opts.monitor.uptime;
                    if (nombre == "temperatura")
                        return !cli_opts.monitor.temperatura;

                    return true;
                }),
            collectors.end());
    }



    // =========================================================================
    // MODO ONCE
    // =========================================================================
    if (cli_opts.once)
    {
        // arg_parser deja format = "json" por defecto, así que se mira argv
        // para saber si el usuario pasó --format de forma explícita.
        bool format_explicito = false;
        for (int i = 1; i < argc; ++i)
        {
            if (std::string(argv[i]) == "--format")
            {
                format_explicito = true;
                break;
            }
        }

        const std::string formato = chuspapulse::config::resolverFormatoOnce(
            cfg, format_explicito, cli_opts.format);

        return run_once_mode(collectors, formato);
    }

    // =========================================================================
    // MODO DAEMON (comportamiento original - sin cambios)
    // =========================================================================

    log.info("Puerto: "        + std::to_string(cfg.servidor.puerto));
    log.info("Base de datos: " + cfg.storage.ruta_db);

    // Abrir el almacenamiento (el constructor inicializa el esquema)
    chuspapulse::storage::Storage storage(cfg.storage.ruta_db);


    // Gestor de alertas con umbrales leídos desde pulso.toml
        // Conexión propia a la misma base de datos para guardar y consultar alertas
    SQLite::Database alertasDb(
        cfg.storage.ruta_db,
        SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE,
        5000);  // espera hasta 5 s si el sampler está escribiendo
    chuspapulse::storage::inicializarEsquema(alertasDb);
    chuspapulse::alertas::GestorAlertas gestorAlertas(alertasDb);
    gestorAlertas.addAlerta(chuspapulse::alertas::AlertaUmbral(
        "cpu", static_cast<float>(cfg.umbrales.cpu_max), '>'));
    gestorAlertas.addAlerta(chuspapulse::alertas::AlertaUmbral(
        "ram", static_cast<float>(cfg.umbrales.ram_max), '>'));
    gestorAlertas.addAlerta(chuspapulse::alertas::AlertaUmbral(
        "disk", static_cast<float>(cfg.umbrales.disco_max), '>'));

    // Cuando una alerta se dispara, queda registrada en el log
    gestorAlertas.setCallback([](const std::string& mensaje) {
        chuspapulse::utils::logging::Logger::instancia().warn(mensaje);
    });

    log.info("GestorAlertas activo -> Umbrales: CPU=" +
             std::to_string(cfg.umbrales.cpu_max) + "%, RAM=" +
             std::to_string(cfg.umbrales.ram_max) + "%, Disco=" +
             std::to_string(cfg.umbrales.disco_max) + "%");

    // Sampler (bucle de colección); en cada ciclo evalúa las alertas.
    // --interval prevalece sobre sampler.intervalo_segundos.
    // Con SIGHUP el intervalo se aplica sin reiniciar (ver el bucle principal).
    const int intervalo_ms = chuspapulse::cli::resolver_intervalo_ms(cli_opts, cfg);
    log.info("Intervalo de muestreo: " + std::to_string(intervalo_ms) + " ms");

    chuspapulse::sampler::Sampler sampler(
        collectors,
        storage,
        intervalo_ms,
        [&gestorAlertas](const chuspapulse::core::Snapshot& snap) {
            gestorAlertas.evaluar(construirMetricSnapshot(snap));
        }
    );
    sampler.iniciar();


    // Signal handler
    setupSignalHandler();

    // Servidor HTTP + handlers
    httplib::Server server;
    chuspapulse::formatters::FormatterJSON formatterJson;

    auto start_time = std::chrono::steady_clock::now();

    // GET /health
    server.Get("/health", [&start_time](
        const httplib::Request&,
        httplib::Response& res)
    {
        res.set_content(
            chuspapulse::http::handleHealth(start_time),
            "application/json"
        );
    });

    // GET /ready — 200 si storage y sampler están disponibles, 503 si no
    server.Get("/ready", [&storage, &sampler](
        const httplib::Request&,
        httplib::Response& res)
    {
        const auto resultado = chuspapulse::http::handleReadiness({
            {"storage", [&storage]() { storage.total(); return true; }},
            {"sampler", [&sampler]() { return sampler.corriendo(); }},
        });

        res.status = resultado.status;
        res.set_content(resultado.cuerpo, "application/json");
    });

    // GET /version
    // - 200: JSON con la version (application/json), generado por handleVersion().
    // - 400: JSON {"error":"parametros no soportados"} si la peticion incluye
    //        parametros o query string.
    // - 500: JSON {"error":"error interno"} si falla la generacion de la respuesta.
server.Get("/version", [](
    const httplib::Request& req,
    httplib::Response& res)
{
    if (!req.params.empty()) {
        res.status = 400;
        res.set_content(
            R"({"error":"parametros no soportados"})",
            "application/json"
        );
        return;
    }

    try {
        res.set_content(
            chuspapulse::http::handleVersion(),
            "application/json"
        );
    } catch (...) {
        res.status = 500;
        res.set_content(
            R"({"error":"error interno"})",
            "application/json"
        );
    }
});
    // GET /config
    // - 200: JSON con la configuracion publica (application/json), generado por
    //        handleConfig().
    // - 400: JSON {"error":"parametros no soportados"} si la peticion incluye
    //        parametros o query string.
    // - 500: JSON {"error":"error interno"} si falla la generacion de la
    //        respuesta; no se expone el detalle de la excepcion.
    server.Get("/config", [&cfg](
        const httplib::Request& req,
        httplib::Response& res)
    {
        if (!req.params.empty()) {
            res.status = 400;
            res.set_content(
                R"({"error":"parametros no soportados"})",
                "application/json"
            );
            return;
        }

        try {
            res.set_content(
                chuspapulse::http::handleConfig(cfg),
                "application/json"
            );
        } catch (...) {
            res.status = 500;
            res.set_content(
                R"({"error":"error interno"})",
                "application/json"
            );
        }
    });

    // GET /alerts
    server.Get("/alerts", [&storage, &gestorAlertas](
        const httplib::Request& req,
        httplib::Response& res)
    {
        const auto respuesta = chuspapulse::http::responderAlertas(
            !req.params.empty(),
            [&storage, &gestorAlertas]() {
                chuspapulse::MetricSnapshot snap;  // en ceros si todavía no hay datos
                if (auto ultimo = storage.last()) {
                    snap = construirMetricSnapshot(*ultimo);
                }
                return chuspapulse::http::handleAlerts(gestorAlertas, snap);
            });

        res.status = respuesta.status;
        res.set_content(respuesta.cuerpo, "application/json");
    });


    // GET /metrics — último snapshot de Storage en formato Prometheus
    chuspapulse::http::HandleMetrics(server, storage);

    // GET /history
    chuspapulse::http::registrarHistory(server, storage, formatterJson);

    // GET /metrics/prometheus
    chuspapulse::http::registrarPrometheus(server, storage);
    // GET /alerts/history
    chuspapulse::http::registrarAlertsHistory(server, gestorAlertas);

    // GET /processes/top
    chuspapulse::http::registrarProcessesTop(server);


    // Arrancar servidor HTTP en thread separado.
    // Host y puerto se copian porque cfg puede reemplazarse al recibir SIGHUP.
    const std::string http_host = cfg.servidor.host;
    const int http_puerto = cfg.servidor.puerto;
    std::thread http_thread([&, http_host, http_puerto]() {
        log.info("Servidor HTTP escuchando en " +
                 http_host + ":" +
                 std::to_string(http_puerto));
        server.listen(http_host.c_str(), http_puerto);
    });

    // Esperar senal de shutdown (bucle infinito)
    while (isRunning.load()) {
        // SIGHUP: releer y validar la configuracion sin detener el proceso.
        // Si es valida pasa a ser la configuracion activa. El intervalo de
        // muestreo (sampler.intervalo_segundos) se aplica en caliente; el
        // servidor, la base de datos, el logger y los umbrales siguen con los
        // valores del arranque hasta reiniciar. Si es invalida se conserva
        // la activa.
        if (consume_reload_request()) {
            log.info("SIGHUP recibido: recargando configuracion desde " + config_path);

            chuspapulse::config::Config recargada = cfg;
            std::string error;

            if (chuspapulse::config::recargar(config_path, recargada, error)) {
                const auto campos = chuspapulse::config::camposModificados(cfg, recargada);

                if (campos.empty()) {
                    log.info("Configuracion recargada y valida: sin cambios.");
                } else {
                    // sampler.intervalo_segundos se aplica en caliente; el resto
                    // de los campos modificados requiere reiniciar el agente.
                    std::string lista;
                    bool cambio_intervalo = false;
                    for (const auto& campo : campos) {
                        if (campo == "sampler.intervalo_segundos") {
                            cambio_intervalo = true;
                            continue;
                        }
                        if (!lista.empty()) lista += ", ";
                        lista += campo;
                    }

                    if (cambio_intervalo) {
                        // --interval prevalece sobre el archivo (ver resolver_intervalo_ms).
                        const int anterior_ms = sampler.intervaloMs();
                        const int nuevo_ms =
                            chuspapulse::cli::resolver_intervalo_ms(cli_opts, recargada);
                        if (nuevo_ms == anterior_ms) {
                            log.info("sampler.intervalo_segundos cambio en el archivo, "
                                     "pero --interval prevalece: se conserva " +
                                     std::to_string(anterior_ms) + " ms.");
                        } else {
                            sampler.establecerIntervaloMs(nuevo_ms);
                            log.info("Intervalo de muestreo actualizado sin reiniciar: " +
                                     std::to_string(anterior_ms) + " ms -> " +
                                     std::to_string(nuevo_ms) + " ms");
                        }
                    }

                    if (lista.empty()) {
                        log.info("Configuracion recargada y valida.");
                    } else {
                        log.warn("Configuracion recargada y valida. Campos modificados "
                                 "que requieren reiniciar el agente: " + lista);
                    }
                }

                cfg = recargada;
            } else {
                log.error("No se pudo recargar la configuracion: " + error +
                          ". Se conserva la configuracion activa.");
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // Shutdown limpio
    log.info("Senal recibida — iniciando shutdown...");
    server.stop();
    if (http_thread.joinable()) http_thread.join();
    sampler.detener();
    log.info("chuspapulse detenido correctamente.");

    return 0;
}

#endif // CHUSPAPULSE_PROCESSES_TEST
