#ifndef UPTIME_COLLECTOR_H
#define UPTIME_COLLECTOR_H

#include <cstdint>
#include <string>

/**
 * Estructura que almacena el tiempo de actividad del sistema.
 */
struct UptimeInfo {
    uint64_t total_seconds;
    uint32_t days;
    uint32_t hours;
    uint32_t minutes;
    uint32_t seconds;
    std::string formatted;
};

/**
 * Lee el archivo virtual /proc/uptime y extrae el uptime del sistema.
 *
 * Esta función no lanza excepciones ni aborta el proceso. Si /proc/uptime no
 * puede abrirse, su contenido es inválido o vacío, o el valor está fuera de
 * rango, escribe un mensaje descriptivo en std::cerr con el prefijo
 * [uptime_collector] y devuelve un estado controlado.
 *
 * @return Una estructura UptimeInfo con el tiempo total y formateado. Ante un
 *         fallo de recolección devuelve todos los campos en cero y
 *         formatted = "0d 0h 0m 0s".
 */
UptimeInfo getUptime();

#endif // UPTIME_COLLECTOR_H