#include "handler_config.hpp"
#include "core/version.hpp"

#include <nlohmann/json.hpp>
#include <string>

namespace chuspapulse::http {

/**
 * @brief Serializa los campos no sensibles de config en JSON.
 *
 * Convierte `sampler.intervalo_segundos` a milisegundos multiplicando por
 * 1000, ya que la issue especifica el campo como `interval_ms`.
 *
 * La serialización usa nlohmann::ordered_json, que escapa comillas, barras
 * invertidas, saltos de línea, tabulaciones y demás caracteres de control, y
 * conserva el orden de los campos. Los bytes que no sean UTF-8 válido se
 * reemplazan por U+FFFD para no producir una excepción ni JSON inválido.
 *
 * @param config  Configuración activa de la instancia ChuspaPulse.
 * @return        String JSON con los cinco campos públicos.
 */
std::string handleConfig(const chuspapulse::config::Config& config) {
    const int interval_ms = config.sampler.intervalo_segundos * 1000;

    nlohmann::ordered_json json;
    json["interval_ms"]   = interval_ms;
    json["http_port"]     = config.servidor.puerto;
    json["log_level"]     = config.nivel_log;
    json["output_format"] = config.output_format;
    json["version"]       = chuspapulse::APP_VERSION;

    return json.dump(-1, ' ', false, nlohmann::ordered_json::error_handler_t::replace);
}

} // namespace chuspapulse::http
