#include "uptime_collector.hpp"

#ifdef _WIN32

#include <cstdint>
#include <sstream>
#include <string>
#include <windows.h>

namespace chuspapulse::platform::windows {

UptimeInfo getUptimeWindows() {
    const std::uint64_t total_seconds =
        static_cast<std::uint64_t>(GetTickCount64() / 1000);

    UptimeInfo info{};
    info.total_seconds = total_seconds;

    info.days = static_cast<std::uint32_t>(total_seconds / 86400);
    std::uint64_t remaining = total_seconds % 86400;

    info.hours = static_cast<std::uint32_t>(remaining / 3600);
    remaining %= 3600;

    info.minutes = static_cast<std::uint32_t>(remaining / 60);
    info.seconds = static_cast<std::uint32_t>(remaining % 60);

    std::ostringstream formatted;
    formatted << info.days << "d "
              << info.hours << "h "
              << info.minutes << "m "
              << info.seconds << "s";
    info.formatted = formatted.str();

    return info;
}

} // namespace chuspapulse::platform::windows

// En Windows no se compila collectors/uptime/uptime_collector.cpp (lee
// /proc/uptime), asi que CollectorUptime usa esta definicion de ::getUptime().
UptimeInfo getUptime() {
    return chuspapulse::platform::windows::getUptimeWindows();
}

#endif // _WIN32
