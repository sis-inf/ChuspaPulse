add_executable(chuspapulse main.cpp)

target_sources(chuspapulse PRIVATE
    cli/arg_parser.cpp
    collectors/bateria/bateria_collector.cpp
    # disk_usage.cpp es multiplataforma: usa Win32 en Windows y statvfs en
    # Linux/macOS, por lo que no se condiciona.
    collectors/disk/disk_usage.cpp
    collectors/memory/ram_usage.cpp
    collectors/network/net_usage.cpp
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

# Fuentes Linux-only: no se compilan en plataforma WIN32.
# Incluyen el colector de CPU (lee /proc/stat) y los lectores legacy de /proc
# usados por SystemMonitor, que no forma parte del target de Windows.
if(NOT WIN32)
    target_sources(chuspapulse PRIVATE
        platform/linux/collector_cpu.cpp
        collectors/uptime/uptime_collector.cpp
        collectors/cpu/cpu_usage.cpp
        collectors/network/network_io.cpp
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

# La prueba del handler se registra aqui para mantener tests/CMakeLists.txt
# fuera de los cambios del issue #1838.
if(BUILD_TESTS)
    enable_testing()
    include(GoogleTest)

    add_executable(test_processes_integration
        ${PROJECT_SOURCE_DIR}/tests/automatizados/integration/test_processes.cpp
        main.cpp
        ${PROJECT_SOURCE_DIR}/src/collectors/procesos/top_procesos.cpp
        ${PROJECT_SOURCE_DIR}/src/collectors/memory/ram_usage.cpp
        ${PROJECT_SOURCE_DIR}/src/utils/logging/logger.cpp
    )
    target_compile_definitions(test_processes_integration PRIVATE
        CHUSPAPULSE_PROCESSES_TEST
    )
    target_include_directories(test_processes_integration PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
    )
    target_link_libraries(test_processes_integration PRIVATE
        httplib
        nlohmann_json::nlohmann_json
        GTest::gtest
        GTest::gtest_main
    )

    if(WIN32)
        target_link_libraries(test_processes_integration PRIVATE Psapi)
    else()
        target_link_libraries(test_processes_integration PRIVATE Threads::Threads)
    endif()

    gtest_discover_tests(test_processes_integration)
endif()
