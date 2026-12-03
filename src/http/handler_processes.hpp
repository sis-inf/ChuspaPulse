#pragma once

#include <functional>
#include <string>
#include <vector>

#include <httplib.h>

#include "collectors/procesos/top_procesos.hpp"

namespace chuspapulse::http {

/**
 * @brief Fuente de procesos usada por GET /processes/top.
 *
 * Recibe el límite ya validado (1 a 100) y devuelve hasta esa cantidad de
 * procesos ordenados de mayor a menor uso combinado de CPU y memoria.
 */
using ObtenedorProcesos = std::function<
    std::vector<chuspapulse::collectors::procesos::ProcesoInfo>(int)>;

/**
 * @brief Serializa una lista de procesos con la forma documentada en el
 *        OpenAPI: `{"processes":[{"pid","nombre","cpu","memoria"}]}`.
 *
 * `cpu` es el porcentaje aproximado de uso y `memoria` la memoria residente
 * (RSS) en bytes.
 *
 * @param procesos Procesos a serializar.
 * @return JSON listo para enviar como cuerpo HTTP.
 */
std::string serializarProcesosTop(
    const std::vector<chuspapulse::collectors::procesos::ProcesoInfo>& procesos);

/**
 * @brief Registra el endpoint GET /processes/top.
 *
 * Parámetro opcional `limit`: entero entre 1 y 100 (por defecto 10). Cualquier
 * otro parámetro de la query se rechaza con 400.
 *
 * Respuestas:
 * - 200 con `{"processes":[...]}` (application/json).
 * - 400 `{"error":"..."}` si `limit` es inválido o se envía un parámetro no
 *   soportado.
 * - 500 `{"error":"error interno"}` si falla la recolección o la
 *   serialización.
 *
 * @param servidor Servidor donde se registra la ruta.
 * @param obtener  Fuente de procesos; por defecto usa `getTopProcesos()`.
 */
void registrarProcessesTop(
    httplib::Server& servidor,
    ObtenedorProcesos obtener = [](int limite) {
        return chuspapulse::collectors::procesos::getTopProcesos(limite);
    });

} // namespace chuspapulse::http
