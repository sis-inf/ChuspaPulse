#include "handler_config.hpp"
#include "core/version.hpp"

#include <cstdio>
#include <sstream>
#include <string>

namespace chuspapulse::http {

/**
 * @brief Escapa caracteres especiales JSON en un string.
 *
 * Escapa `"` y `\`, los saltos de línea, tabuladores y cualquier otro
 * carácter de control (menor que 0x20, como `\u00XX`) para evitar JSON
 * malformado si algún campo de configuración contiene esos caracteres.
 *
 * @param s  String original.
 * @return   String con caracteres especiales escapados.
 */
static std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (const char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x",
                                  static_cast<unsigned>(static_cast<unsigned char>(c)));
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

/**
 * @brief Serializa los campos no sensibles de config en JSON.
 *
 * Convierte `sampler.intervalo_segundos` a milisegundos multiplicando por
 * 1000 usando `long long` para evitar desbordamiento, ya que la issue
 * especifica el campo como `interval_ms`.
 *
 * Si ocurre un error inesperado durante la serialización no se propaga la
 * excepción: se devuelve un JSON de error bien formado.
 *
 * @param config  Configuración activa de la instancia ChuspaPulse.
 * @return        String JSON con los cinco campos públicos, o
 *                `{"error":"error interno"}` ante un fallo inesperado.
 */
std::string handleConfig(const chuspapulse::config::Config& config) {
    try {
        const long long interval_ms =
            static_cast<long long>(config.sampler.intervalo_segundos) * 1000LL;

        std::ostringstream json;
        json << "{"
             << "\"interval_ms\":"   << interval_ms                            << ","
             << "\"http_port\":"     << config.servidor.puerto                 << ","
             << "\"log_level\":\""   << jsonEscape(config.nivel_log)   << "\","
             << "\"output_format\":\"" << jsonEscape(config.output_format) << "\","
             << "\"version\":\""     << chuspapulse::APP_VERSION << "\""
             << "}";

        return json.str();
    } catch (...) {
        return R"({"error":"error interno"})";
    }
}

} // namespace chuspapulse::http
