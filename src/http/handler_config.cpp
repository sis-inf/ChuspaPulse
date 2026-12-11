#include "handler_config.hpp"
#include "core/version.hpp"

#include <nlohmann/json.hpp>

#include <limits>
#include <string>

namespace chuspapulse::http {

/**
 * @brief Serializa los campos no sensibles de config en JSON.
 *
 * Convierte `sampler.intervalo_segundos` a milisegundos multiplicando por
 * 1000, ya que la issue especifica el campo como `interval_ms`. Antes de
 * multiplicar se valida que el valor sea no negativo y que el resultado
 * quepa en un `long long`.
 *
 * La serialización usa nlohmann::ordered_json, que escapa comillas, barras
 * invertidas, saltos de línea, tabulaciones y demás caracteres de control, y
 * conserva el orden de los campos. Los bytes que no sean UTF-8 válido se
 * reemplazan por U+FFFD para no producir una excepción ni JSON inválido.
 *
 * @param config  Configuración activa de la instancia ChuspaPulse.
 * @return        String JSON con los cinco campos públicos, o un JSON
 *                `{"error":...}` si el intervalo está fuera de rango o
 *                ocurre un fallo inesperado.
 */
std::string handleConfig(const chuspapulse::config::Config& config) {
    try {
        const long long intervalo =
            static_cast<long long>(config.sampler.intervalo_segundos);
        constexpr long long kMaxSegundos =
            std::numeric_limits<long long>::max() / 1000LL;

        if (intervalo < 0 || intervalo > kMaxSegundos) {
            return R"({"error":"intervalo_segundos fuera de rango"})";
        }

        nlohmann::ordered_json json;
        json["interval_ms"]   = intervalo * 1000LL;
        json["http_port"]     = config.servidor.puerto;
        json["log_level"]     = config.nivel_log;
        json["output_format"] = config.output_format;
        json["version"]       = std::string(chuspapulse::APP_VERSION);

        return json.dump(-1, ' ', false,
                         nlohmann::json::error_handler_t::replace);
    } catch (...) {
        return R"({"error":"error interno"})";
    }
}

} // namespace chuspapulse::http
