message(STATUS "Tests are enabled (CHUSPAPULSE_BUILD_TESTS=ON)")
include(GoogleTest)

# En Windows no se enlazan pthread ni dl: la CRT provee el soporte de hilos y
# no existe libdl. En Linux/macOS se mantiene el enlace de siempre.
if(NOT WIN32)
    set(CHUSPAPULSE_THREAD_LIBS Threads::Threads)
    set(CHUSPAPULSE_DL_LIBS ${CMAKE_DL_LIBS})
else()
    set(CHUSPAPULSE_THREAD_LIBS "")
    set(CHUSPAPULSE_DL_LIBS "")
endif()

# Apply AddressSanitizer flags if BUILD_WITH_ASAN is enabled
if(BUILD_WITH_ASAN)
    message(STATUS "Building tests with AddressSanitizer enabled")
    set(ASAN_FLAGS "-fsanitize=address,undefined -fno-omit-frame-pointer")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${ASAN_FLAGS}")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${ASAN_FLAGS}")
endif()

add_executable(test_types
    automatizados/unit/test_types.cpp
)
target_include_directories(test_types PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_types PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_types)

add_executable(test_arg_parser
    automatizados/unit/test_arg_parser.cpp
    ${PROJECT_SOURCE_DIR}/src/cli/arg_parser.cpp
)
target_include_directories(test_arg_parser PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_arg_parser PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_arg_parser)

add_executable(test_config
    test_config.cpp
    ${PROJECT_SOURCE_DIR}/src/config/config.cpp
)
target_include_directories(test_config PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_config PRIVATE
    tomlplusplus::tomlplusplus
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_config)

add_executable(test_config_completo
    automatizados/unit/test_config_completo.cpp
    ${PROJECT_SOURCE_DIR}/src/config/config.cpp
    ${PROJECT_SOURCE_DIR}/src/cli/arg_parser.cpp
)
target_include_directories(test_config_completo PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_config_completo PRIVATE
    tomlplusplus::tomlplusplus
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_config_completo)

add_executable(test_storage
    storage/test_storage.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/storage.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/schema.cpp
)
target_include_directories(test_storage PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_storage PRIVATE
    GTest::gtest
    GTest::gtest_main
    SQLiteCpp
    sqlite3
    ${CHUSPAPULSE_THREAD_LIBS}
    ${CHUSPAPULSE_DL_LIBS}
)
gtest_discover_tests(test_storage)

add_executable(test_sampler_intervalo
    automatizados/unit/test_sampler_intervalo.cpp
    ${PROJECT_SOURCE_DIR}/src/sampler/sampler.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/storage.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/schema.cpp
)
target_include_directories(test_sampler_intervalo PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_sampler_intervalo PRIVATE
    GTest::gtest
    GTest::gtest_main
    SQLiteCpp
    sqlite3
    ${CHUSPAPULSE_THREAD_LIBS}
    ${CHUSPAPULSE_DL_LIBS}
)
gtest_discover_tests(test_sampler_intervalo)
add_executable(test_disk_usage
    automatizados/test_disk_usage.cpp
)
target_include_directories(test_disk_usage PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_disk_usage PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_disk_usage)
add_executable(test_formatter_prometheus
    formatters/test_formatter_prometheus.cpp
    ${PROJECT_SOURCE_DIR}/src/formatters/formatter_prometheus.cpp
)
target_include_directories(test_formatter_prometheus PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_formatter_prometheus PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_formatter_prometheus)

add_executable(test_ram_usage
    automatizados/test_ram_usage.cpp
    ${PROJECT_SOURCE_DIR}/src/collectors/memory/ram_usage.cpp
)
target_include_directories(test_ram_usage PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_ram_usage PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_ram_usage)

# GetConfigReturns200 necesita un agente escuchando en localhost:8080,
# por eso se excluye de la ejecución automática.
add_executable(test_config_integration
    automatizados/integration/test_config.cpp
    ${PROJECT_SOURCE_DIR}/src/config/config.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/signal_handler.cpp
    ${PROJECT_SOURCE_DIR}/src/http/handler_alerts_history.cpp
    ${PROJECT_SOURCE_DIR}/src/alertas/alerta_umbral.cpp
    ${PROJECT_SOURCE_DIR}/src/alertas/gestor_alertas.cpp
)
target_include_directories(test_config_integration PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_config_integration PRIVATE
    tomlplusplus::tomlplusplus
    httplib
    nlohmann_json::nlohmann_json
    SQLiteCpp
    sqlite3
    GTest::gtest
    GTest::gtest_main
    ${CHUSPAPULSE_THREAD_LIBS}
)
gtest_discover_tests(test_config_integration
    TEST_FILTER "-IntegrationConfigTest.GetConfigReturns200"
)

add_executable(test_alerta_umbral
    automatizados/unit/test_alerta_umbral.cpp
    ${PROJECT_SOURCE_DIR}/src/alertas/alerta_umbral.cpp
)
target_include_directories(test_alerta_umbral PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_alerta_umbral PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_alerta_umbral)

add_executable(test_gestor_alertas
    automatizados/unit/test_gestor_alertas.cpp
    ${PROJECT_SOURCE_DIR}/src/alertas/alerta_umbral.cpp
    ${PROJECT_SOURCE_DIR}/src/alertas/gestor_alertas.cpp
)
target_include_directories(test_gestor_alertas PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_gestor_alertas PRIVATE
    SQLiteCpp
    sqlite3
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_gestor_alertas)
add_executable(test_alerts_integration
    automatizados/integration/test_alerts.cpp
    ${PROJECT_SOURCE_DIR}/src/http/handler_alerts.cpp
    ${PROJECT_SOURCE_DIR}/src/alertas/alerta_umbral.cpp
    ${PROJECT_SOURCE_DIR}/src/alertas/gestor_alertas.cpp
)
target_include_directories(test_alerts_integration PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_alerts_integration PRIVATE
    GTest::gtest
    GTest::gtest_main
    httplib
    nlohmann_json::nlohmann_json
    ${CHUSPAPULSE_THREAD_LIBS}
    SQLiteCpp
    sqlite3
)
gtest_discover_tests(test_alerts_integration)
add_executable(test_alertas_persistencia
    automatizados/unit/test_alertas_persistencia.cpp
    ${PROJECT_SOURCE_DIR}/src/alertas/alerta_umbral.cpp
    ${PROJECT_SOURCE_DIR}/src/alertas/gestor_alertas.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/schema.cpp
)
target_include_directories(test_alertas_persistencia PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(test_alertas_persistencia PRIVATE
    SQLiteCpp sqlite3 GTest::gtest GTest::gtest_main)
gtest_discover_tests(test_alertas_persistencia)

add_executable(test_formatter_csv
    formatters/test_formatter_csv.cpp
    ${PROJECT_SOURCE_DIR}/src/formatters/formatter_csv.cpp
)
target_include_directories(test_formatter_csv PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_formatter_csv PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_formatter_csv)

add_executable(test_formatter_text
    formatters/test_formatter_text.cpp
    ${PROJECT_SOURCE_DIR}/src/formatters/formatter_text.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/formato_bytes.cpp
)
target_include_directories(test_formatter_text PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_formatter_text PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_formatter_text)

add_executable(test_formatter_json
    formatters/test_formatter_json.cpp
    ${PROJECT_SOURCE_DIR}/src/formatters/formatter_json.cpp
)
target_include_directories(test_formatter_json PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_formatter_json PRIVATE
    nlohmann_json::nlohmann_json
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_formatter_json)

add_executable(test_metrics_integration
    automatizados/integration/test_metrics.cpp
    ${PROJECT_SOURCE_DIR}/src/http/handler_metrics.cpp
    ${PROJECT_SOURCE_DIR}/src/http/handler_prometheus.cpp
    ${PROJECT_SOURCE_DIR}/src/formatters/formatter_prometheus.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/storage.cpp
    ${PROJECT_SOURCE_DIR}/src/storage/schema.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/logging/logger.cpp
)
target_include_directories(test_metrics_integration PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_metrics_integration PRIVATE
    httplib
    SQLiteCpp
    sqlite3
    GTest::gtest
    GTest::gtest_main
    ${CHUSPAPULSE_THREAD_LIBS}
)
gtest_discover_tests(test_metrics_integration)

add_executable(test_health_integration
    automatizados/integration/test_health.cpp
    ${PROJECT_SOURCE_DIR}/src/http/handler_health.cpp
)
target_include_directories(test_health_integration PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_health_integration PRIVATE
    httplib
    GTest::gtest
    GTest::gtest_main
    ${CHUSPAPULSE_THREAD_LIBS}
)
gtest_discover_tests(test_health_integration)

add_executable(test_bateria_collector
    automatizados/unit/test_bateria_collector.cpp
    ${PROJECT_SOURCE_DIR}/src/collectors/bateria/bateria_collector.cpp
)
target_include_directories(test_bateria_collector PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_bateria_collector PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_bateria_collector)

add_executable(test_ram_usage_unit
    automatizados/unit/test_ram_usage.cpp
    ${PROJECT_SOURCE_DIR}/src/collectors/memory/ram_usage.cpp
)
target_include_directories(test_ram_usage_unit PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_ram_usage_unit PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_ram_usage_unit TEST_PREFIX "unit_")
add_executable(test_net_usage
    automatizados/unit/test_net_usage.cpp
    ${PROJECT_SOURCE_DIR}/src/utils/logging/logger.cpp
)
target_include_directories(test_net_usage PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(test_net_usage PRIVATE
    GTest::gtest
    GTest::gtest_main
)
gtest_discover_tests(test_net_usage)
# test_cpu_usage compila el colector de CPU de Linux (lee /proc/stat), por lo
# que no forma parte del build de Windows.
if(NOT WIN32)
    add_executable(test_cpu_usage
        automatizados/unit/test_cpu_usage.cpp
        ${PROJECT_SOURCE_DIR}/src/collectors/cpu/cpu_usage.cpp
        ${PROJECT_SOURCE_DIR}/src/platform/linux/collector_cpu.cpp
    )
    target_include_directories(test_cpu_usage PRIVATE
        ${PROJECT_SOURCE_DIR}/src
    )
    target_link_libraries(test_cpu_usage PRIVATE
        GTest::gtest
        GTest::gtest_main
    )
    gtest_discover_tests(test_cpu_usage)
endif()