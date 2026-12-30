#ifdef _WIN32

#include "collector_network.hpp"
#include "../../collectors/error_recoleccion.hpp"

// WIN32_LEAN_AND_MEAN excluye headers de Win32 que no se necesitan.
// winsock2.h debe incluirse antes que windows.h e iphlpapi.h para que
// los tipos de red (ws2def/ws2ipdef) usados por netioapi.h esten definidos.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <iphlpapi.h>
#include <netioapi.h>

#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

// GetIfTable2 y FreeMibTable viven en Iphlpapi.lib.
#ifdef _MSC_VER
#pragma comment(lib, "Iphlpapi.lib")
#endif

namespace chuspapulse::collectors {

namespace {

/**
 * @brief Libera la tabla devuelta por GetIfTable2 al salir del ambito,
 *        incluso si se produce un error durante la suma de contadores.
 */
class TablaInterfaces {
public:
    explicit TablaInterfaces(PMIB_IF_TABLE2 tabla) : tabla_(tabla) {}
    ~TablaInterfaces() {
        if (tabla_ != nullptr) {
            FreeMibTable(tabla_);
        }
    }
    TablaInterfaces(const TablaInterfaces&) = delete;
    TablaInterfaces& operator=(const TablaInterfaces&) = delete;

    PMIB_IF_TABLE2 get() const { return tabla_; }

private:
    PMIB_IF_TABLE2 tabla_;
};

/**
 * @brief Indica si una interfaz debe sumarse: activa, no loopback y no
 *        filtro (los filtros de Windows repiten los contadores de la
 *        interfaz fisica y duplicarian el trafico).
 */
bool esInterfazValida(const MIB_IF_ROW2& fila) {
    if (fila.Type == IF_TYPE_SOFTWARE_LOOPBACK) {
        return false;
    }
    if (fila.OperStatus != IfOperStatusUp) {
        return false;
    }
    if (fila.InterfaceAndOperStatusFlags.FilterInterface) {
        return false;
    }
    return true;
}

} // namespace

std::string CollectorNetwork::nombre() const {
    return "network";
}

/**
 * Consulta la IP Helper API (GetIfTable2) y suma los contadores de bytes y
 * paquetes recibidos/transmitidos de las interfaces activas no-loopback.
 *
 * Retorna contadores acumulados desde el arranque, con los mismos nombres
 * que el collector Linux (network.rx_bytes, network.tx_bytes) y, ademas,
 * network.rx_packets y network.tx_packets.
 */
std::vector<chuspapulse::core::Metrica> CollectorNetwork::recolectar() {
    PMIB_IF_TABLE2 tabla_cruda = nullptr;
    const DWORD resultado = GetIfTable2(&tabla_cruda);
    if (resultado != NO_ERROR) {
        if (tabla_cruda != nullptr) {
            FreeMibTable(tabla_cruda);
        }
        throw ErrorRecoleccion(
            "GetIfTable2 fallo (codigo: " +
            std::to_string(static_cast<unsigned long>(resultado)) + ")"
        );
    }

    const TablaInterfaces tabla(tabla_cruda);
    if (tabla.get() == nullptr) {
        throw ErrorRecoleccion("GetIfTable2 devolvio una tabla nula");
    }

    std::uint64_t total_rx_bytes   = 0;
    std::uint64_t total_tx_bytes   = 0;
    std::uint64_t total_rx_packets = 0;
    std::uint64_t total_tx_packets = 0;
    bool hay_interfaces = false;

    for (ULONG i = 0; i < tabla.get()->NumEntries; ++i) {
        const MIB_IF_ROW2& fila = tabla.get()->Table[i];
        if (!esInterfazValida(fila)) {
            continue;
        }

        total_rx_bytes   += fila.InOctets;
        total_tx_bytes   += fila.OutOctets;
        total_rx_packets += fila.InUcastPkts + fila.InNUcastPkts;
        total_tx_packets += fila.OutUcastPkts + fila.OutNUcastPkts;
        hay_interfaces = true;
    }

    if (!hay_interfaces) {
        throw ErrorRecoleccion(
            "No se encontraron interfaces de red activas no-loopback"
        );
    }

    // Timestamp actual en segundos Unix
    const std::int64_t ahora = static_cast<std::int64_t>(std::time(nullptr));

    return {
        {"network.rx_bytes",   static_cast<double>(total_rx_bytes),   "bytes",    ahora},
        {"network.tx_bytes",   static_cast<double>(total_tx_bytes),   "bytes",    ahora},
        {"network.rx_packets", static_cast<double>(total_rx_packets), "paquetes", ahora},
        {"network.tx_packets", static_cast<double>(total_tx_packets), "paquetes", ahora},
    };
}

} // namespace chuspapulse::collectors

#endif // _WIN32
