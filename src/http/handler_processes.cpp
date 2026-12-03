#include "http/handler_processes.hpp"

#include <cstddef>
#include <exception>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

namespace chuspapulse::http {

namespace {

/// Límite por defecto y máximo admitido para el parámetro `limit`.
constexpr int kLimiteDefecto = 10;
constexpr int kLimiteMaximo  = 100;

/// Convierte el texto completo a entero positivo; falla si está vacío o si
/// contiene cualquier carácter que no sea un dígito. No se aceptan espacios,
/// signos ni sufijos como los que toleraría `std::stoll`.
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
        // El máximo válido es 100; este tope evita desbordar con entradas
        // absurdamente largas sin cambiar el resultado de la validación.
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

void registrarProcessesTop(httplib::Server& servidor, ObtenedorProcesos obtener)
{
    servidor.Get("/processes/top",
        [obtener = std::move(obtener)](
            const httplib::Request& req,
            httplib::Response& res)
    {
        // Solo se admite `limit`; cualquier otro parámetro se rechaza para no
        // dar por válidas peticiones que el cliente cree filtradas.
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
