#pragma once

#include <string>
#include <vector>

#include "iformatter.hpp"

namespace chuspapulse::formatters {

class FormatterPrometheus : public IFormatter {
public:
    std::string formato() const override;

    std::string contentType() const override;

        /**
     * @brief Serializa un snapshot en el formato de exposición de Prometheus
     *        (text/plain; version=0.0.4).
     *
     * - Un snapshot sin métricas produce una cadena vacía, que es una
     *   exposición válida.
     * - Cada nombre se normaliza con normalizarNombre(). Si el nombre trae
     *   etiquetas con la forma {nombre="valor",...}, se conservan y se
     *   escapan sus valores: '\' -> "\\", '"' -> "\"" y salto de línea ->
     *   "\n". Si no tienen esa forma, todo el nombre se normaliza para no
     *   generar una línea inválida.
     * - Se emite una sola línea # HELP con una descripción específica por
     *   métrica y una # TYPE por familia: `counter` para los contadores
     *   acumulados de red (`net.rx`, `net.tx`, `network.rx_bytes`,
     *   `network.tx_bytes`, entre otros) y `gauge` para uso, capacidad y
     *   estado actual. El texto de HELP escapa '\' y salto de línea.
     * - Los valores no finitos se escriben como "NaN", "+Inf" y "-Inf"; el
     *   resto con 15 dígitos significativos.
     * - Las métricas se agrupan por nombre y se separan con una línea en
     *   blanco.
     */
    std::string formatear(
        const chuspapulse::core::Snapshot& snapshot) const override;

    /**
     * @brief Prometheus expone solo el estado actual, por lo que se serializa
     *        únicamente el último snapshot del historial.
     *
     * Un historial vacío produce una cadena vacía.
     */
    std::string formatearHistorial(
        const std::vector<chuspapulse::core::Snapshot>& snapshots) const override;

    /**
     * @brief Convierte un nombre interno (sin etiquetas) en un nombre
     *        Prometheus válido: [a-zA-Z_:][a-zA-Z0-9_:]*.
     *
     * Antepone "chuspapulse_" y reemplaza cada carácter que no sea letra
     * ASCII, dígito ni '_' por '_' (también ':', reservado para reglas de
     * grabación). Es determinista: el mismo nombre siempre da el mismo
     * resultado. Ejemplo: "disk.sda-1 used" -> "chuspapulse_disk_sda_1_used".
     *
     * Si en un snapshot dos nombres distintos dan el mismo resultado,
     * formatear() les agrega un sufijo con un hash del nombre original
     * para no fusionarlos en silencio.
     */
    static std::string normalizarNombre(const std::string& nombre);
};

} // namespace chuspapulse::formatters
