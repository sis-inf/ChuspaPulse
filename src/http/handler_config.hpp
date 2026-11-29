#pragma once

#include <string>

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

template <typename Peticion, typename Respuesta>
void responderConfig(const Peticion& req, Respuesta& res,
                     const chuspapulse::config::Config& config) {
    if (!req.params.empty()) {
        res.status = 400;
        res.set_content(R"({"error":"parametros no soportados"})",
                        "application/json");
        return;
    }

    try {
        res.set_content(handleConfig(config), "application/json");
        res.status = 200;
    } catch (...) {
        res.status = 500;
        res.set_content(R"({"error":"error interno"})", "application/json");
    }
}

} // namespace chuspapulse::http