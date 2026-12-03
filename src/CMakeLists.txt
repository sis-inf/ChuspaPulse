add_executable(chuspapulse main.cpp)

target_sources(chuspapulse PRIVATE
    cli/arg_parser.cpp
    collectors/bateria/bateria_collector.cpp
    collectors/cpu/cpu_usage.cpp
    collectors/disk/disk_usage.cpp
    collectors/memory/ram_usage.cpp
    collectors/network/network_io.cpp
    collectors/network/net_usage.cpp
    collectors/uptime/uptime_collector.cpp
    collectors/loadavg/loadavg_collector.cpp
    collectors/procesos/proc_collector.cpp
    collectors/procesos/top_procesos.cpp
    collectors/temperatura/temp_collector.cpp
    collectors/collector_registry.cpp
    collectors/procesos/collector_procesos.cpp
    collectors/loadavg/collector_loadavg.cpp
    collectors/uptime/collector_uptime.cpp
    collectors/temperatura/collector_temperatura.cpp
    config/config.cpp
    formatters/formatter_json.cpp
    formatters/formatter_csv.cpp
    formatters/formatter_text.cpp
    formatters/formatter_prometheus.cpp
    http/handler_health.cpp
    http/handler_history.cpp
    http/handler_alerts_history.cpp
    http/handler_config.cpp
    http/handler_prometheus.cpp
    http/handler_metrics.cpp
    http/handler_processes.cpp
    sampler/sampler.cpp
    storage/schema.cpp
    storage/storage.cpp
    utils/console_formatter.cpp
    utils/formato_bytes.cpp
    utils/logging/logger.cpp
    utils/signal_handler.cpp
    core/version.hpp
    http/handler_version.hpp
    http/handler_version.cpp
    http/handler_alerts.cpp
    alertas/alerta_umbral.cpp
    alertas/gestor_alertas.cpp
)

# Collector de CPU para Linux: no se compila en plataforma WIN32.
# Lee /proc/stat y define los mismos simbolos que platform/windows/collector_cpu.cpp.
if(NOT WIN32)
    target_sources(chuspapulse PRIVATE
        platform/linux/collector_cpu.cpp
    )
endif()

# Collector de CPU para Windows: solo se compila en plataforma WIN32.
# En Linux/macOS este archivo queda completamente excluido del build.
if(WIN32)
    target_sources(chuspapulse PRIVATE
        platform/windows/collector_cpu.cpp
        platform/windows/uptime_collector.cpp
    )
    target_link_libraries(chuspapulse PRIVATE Psapi)
endif()

target_compile_features(chuspapulse PRIVATE cxx_std_17)

target_include_directories(chuspapulse PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(chuspapulse PRIVATE
    httplib
    nlohmann_json
    tomlplusplus::tomlplusplus
    SQLiteCpp
    sqlite3
)

if(MSVC)
    target_compile_options(chuspapulse PRIVATE /W4)
else()
    target_compile_options(chuspapulse PRIVATE -Wall -Wextra -Wpedantic -O2)
endif()
