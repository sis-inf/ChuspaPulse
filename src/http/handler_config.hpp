#pragma once

#include <string>
#include <httplib.h>

#include "config/config.hpp"

namespace chuspapulse::http {

/**
 * @brief Genera la respuesta JSON para el endpoint GET /config.
 *
 * Serializa los campos no sensibles de @p config en un objeto JSON plano.
 * El campo `interval_ms` se obtiene convirtiendo
 * `config.sampler.intervalo_segundos` a milisegundos (`× 1000`).
 *
 * Ejemplo de respuesta:
 * @code
 * {
 *   "interval_ms": 10000,
 *   "http_port": 8080,
 *   "log_level": "info",
 *   "output_format": "json",
 *   "version": "0.1.0"
 * }
 * @endcode
 *
 * @param config  Configuración activa cargada por `chuspapulse::config::cargar()`.
 * @return        String con el JSON listo para enviar como cuerpo HTTP.
 *
 * @note  La función es pura (sin efectos secundarios) y thread-safe: puede
 *        invocarse desde el callback de httplib sin sincronización adicional.
 *
 * @see chuspapulse::config::Config
 * @see chuspapulse::config::cargar()
 */
std::string handleConfig(const chuspapulse::config::Config& config);

/**
 * @brief Procesa solicitudes HTTP GET /config.
 *
 * Devuelve 400 ante parametros no soportados,
 * 200 ante solicitudes validas y 500 ante errores internos.
 */
inline void handleConfigHttp(
    const httplib::Request& req,
    httplib::Response& res,
    const chuspapulse::config::Config& config)
{
    if (!req.params.empty() ||
        req.target.find('?') != std::string::npos) {
        res.status = 400;
        res.set_content(
            R"({"error":"parametros no soportados"})",
            "application/json"
        );
        return;
    }

    try {
        res.set_content(handleConfig(config), "application/json");
        res.status = 200;
    } catch (...) {
        res.status = 500;
        res.set_content(
            R"({"error":"error interno"})",
            "application/json"
        );
    }
}

} // namespace chuspapulse::http
