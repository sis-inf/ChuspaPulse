#pragma once

#include <functional>
#include <string>
#include <vector>

namespace chuspapulse {
    struct MetricSnapshot;
    namespace alertas { class GestorAlertas; }
}

namespace chuspapulse::http {

/**
 * @brief Datos de una alerta activa tal como se devuelven en GET /alerts.
 */
struct AlertaActiva {
    int id;
    std::string mensaje;
    std::string timestamp;
};

/**
 * @brief Serializa las alertas activas al JSON de GET /alerts.
 *
 * Los campos de texto se escapan con nlohmann::json, por lo que la salida
 * es JSON válido aunque contengan comillas, barras invertidas o
 * caracteres de control.
 */
std::string serializarAlertas(const std::vector<AlertaActiva>& alertas);

/**
 * @brief Genera el JSON de GET /alerts con las alertas activas para el snapshot dado.
 *
 * Devuelve `{"alerts":[{"id":...,"message":"...","timestamp":"..."}]}`; el
 * arreglo queda vacío si no hay alertas activas. Las alertas cuya métrica es
 * desconocida se ignoran. Cualquier otra excepción se propaga a quien llama.
 *
 * Esta función solo genera el cuerpo de la respuesta. La validación de la
 * consulta y los códigos de estado los resuelve responderAlertas().
 */
std::string handleAlerts(const chuspapulse::alertas::GestorAlertas& gestor,
                         const chuspapulse::MetricSnapshot& snap);

/**
 * @brief Respuesta HTTP de GET /alerts: código de estado y cuerpo JSON.
 */
struct RespuestaAlertas {
    int status{200};
    std::string cuerpo;
};

/**
 * @brief Construye la respuesta de GET /alerts con su código de estado.
 *
 * - 400 con JSON de error si la petición trae cualquier cadena de consulta
 *   (el endpoint no admite parámetros).
 * - 500 con JSON de error si generar_cuerpo lanza una excepción inesperada.
 * - 200 con el JSON de alertas en cualquier otro caso.
 *
 * @param tiene_consulta true si la petición incluye parámetros de consulta.
 * @param generar_cuerpo Función que produce el JSON de alertas (normalmente
 *        una llamada a handleAlerts).
 */
RespuestaAlertas responderAlertas(
    bool tiene_consulta,
    const std::function<std::string()>& generar_cuerpo);

} // namespace chuspapulse::http
