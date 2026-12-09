#include <gtest/gtest.h>
#include <httplib.h>

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "collectors/procesos/top_procesos.hpp"

namespace chuspapulse::http {

using ObtenedorProcesos = std::function<
    std::vector<chuspapulse::collectors::procesos::ProcesoInfo>(int)>;

std::string serializarProcesosTop(
    const std::vector<chuspapulse::collectors::procesos::ProcesoInfo>& procesos);

void registrarProcessesTop(
    httplib::Server& servidor,
    ObtenedorProcesos obtener);

} // namespace chuspapulse::http

namespace {

using chuspapulse::collectors::procesos::ProcesoInfo;
using chuspapulse::http::ObtenedorProcesos;

/// Construye un proceso simulado con los valores indicados.
ProcesoInfo crearProceso(int32_t pid,
                         const std::string& nombre,
                         double cpu,
                         uint64_t memoria) {
    ProcesoInfo proceso{};
    proceso.pid = pid;
    proceso.nombre = nombre;
    proceso.cpu_porcentaje = cpu;
    proceso.memoria_rss_bytes = memoria;
    return proceso;
}

/// Proveedor de prueba que devuelve la lista fija respetando el límite.
std::vector<ProcesoInfo> proveedorFijo(int limite) {
    std::vector<ProcesoInfo> procesos = {
        crearProceso(101, "firefox", 87.2, 2048),
        crearProceso(102, "code", 41.9, 4096),
        crearProceso(103, "bash", 3.5, 512),
    };

    if (static_cast<int>(procesos.size()) > limite) {
        procesos.resize(static_cast<std::size_t>(limite));
    }
    return procesos;
}

// Levanta /processes/top con una fuente de procesos controlada.
class IntegrationProcessesTest : public ::testing::Test {
protected:
    httplib::Server servidor_;
    std::thread hilo_;
    int puerto_ = 0;
    std::vector<int> limites_recibidos_;

    void iniciar(ObtenedorProcesos obtener) {
        limites_recibidos_.clear();

        chuspapulse::http::registrarProcessesTop(
            servidor_,
            [this, obtener = std::move(obtener)](int limite) {
                limites_recibidos_.push_back(limite);
                return obtener(limite);
            });

        puerto_ = servidor_.bind_to_any_port("127.0.0.1");
        ASSERT_GT(puerto_, 0);
        hilo_ = std::thread([this]() { servidor_.listen_after_bind(); });
        servidor_.wait_until_ready();
    }

    void TearDown() override {
        servidor_.stop();
        if (hilo_.joinable()) {
            hilo_.join();
        }
    }

    httplib::Result get(const std::string& ruta) {
        httplib::Client cliente("127.0.0.1", puerto_);
        return cliente.Get(ruta);
    }
};

TEST_F(IntegrationProcessesTest, LimitPorDefectoEsDiez) {
    iniciar(proveedorFijo);

    auto res = get("/processes/top");

    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 200);
    ASSERT_EQ(limites_recibidos_.size(), 1U);
    EXPECT_EQ(limites_recibidos_.front(), 10);
}

TEST_F(IntegrationProcessesTest, LimitValidoSePropagaYAcotaLaLista) {
    iniciar(proveedorFijo);

    auto res = get("/processes/top?limit=2");

    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 200);
    ASSERT_EQ(limites_recibidos_.size(), 1U);
    EXPECT_EQ(limites_recibidos_.front(), 2);

    const auto json = nlohmann::json::parse(res->body);
    ASSERT_TRUE(json.contains("processes"));
    ASSERT_TRUE(json["processes"].is_array());
    EXPECT_EQ(json["processes"].size(), 2U);
}

TEST_F(IntegrationProcessesTest, DevuelveLaFormaDocumentadaEnElOpenApi) {
    iniciar(proveedorFijo);

    auto res = get("/processes/top?limit=1");

    ASSERT_TRUE(res);
    ASSERT_EQ(res->status, 200);
    EXPECT_EQ(res->get_header_value("Content-Type"), "application/json");

    const auto json = nlohmann::json::parse(res->body);
    ASSERT_EQ(json["processes"].size(), 1U);

    const auto& proceso = json["processes"][0];
    EXPECT_EQ(proceso["pid"], 101);
    EXPECT_EQ(proceso["nombre"], "firefox");
    EXPECT_DOUBLE_EQ(proceso["cpu"].get<double>(), 87.2);
    EXPECT_EQ(proceso["memoria"], 2048U);
}

TEST_F(IntegrationProcessesTest, AceptaLimiteMinimoYMaximo) {
    iniciar(proveedorFijo);

    auto minimo = get("/processes/top?limit=1");
    auto maximo = get("/processes/top?limit=100");

    ASSERT_TRUE(minimo);
    ASSERT_TRUE(maximo);
    EXPECT_EQ(minimo->status, 200);
    EXPECT_EQ(maximo->status, 200);
    ASSERT_EQ(limites_recibidos_.size(), 2U);
    EXPECT_EQ(limites_recibidos_[0], 1);
    EXPECT_EQ(limites_recibidos_[1], 100);
}

TEST_F(IntegrationProcessesTest, LimitesInvalidosDevuelven400) {
    iniciar(proveedorFijo);

    const std::vector<std::string> invalidos = {
        "0", "-1", "101", "abc", "1.5", "", " 5", "10abc",
    };

    for (const std::string& limite : invalidos) {
        auto res = get("/processes/top?limit=" + limite);

        ASSERT_TRUE(res) << limite;
        EXPECT_EQ(res->status, 400) << limite;

        const auto json = nlohmann::json::parse(res->body);
        EXPECT_TRUE(json.contains("error")) << limite;
    }

    // Ninguna petición inválida debe llegar al recolector.
    EXPECT_TRUE(limites_recibidos_.empty());
}

TEST_F(IntegrationProcessesTest, ParametroNoSoportadoDevuelve400) {
    iniciar(proveedorFijo);

    auto res = get("/processes/top?limite=5");

    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 400);
    EXPECT_TRUE(limites_recibidos_.empty());

    const auto json = nlohmann::json::parse(res->body);
    EXPECT_TRUE(json.contains("error"));
}

TEST_F(IntegrationProcessesTest, ListaVaciaDevuelveArregloVacio) {
    iniciar([](int) { return std::vector<ProcesoInfo>{}; });

    auto res = get("/processes/top");

    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 200);
    EXPECT_EQ(res->body, R"({"processes":[]})");
}

TEST_F(IntegrationProcessesTest, ErrorDelRecolectorDevuelve500) {
    iniciar([](int) -> std::vector<ProcesoInfo> {
        throw std::runtime_error("fallo simulado");
    });

    auto res = get("/processes/top");

    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 500);

    const auto json = nlohmann::json::parse(res->body);
    EXPECT_EQ(json["error"], "error interno");
}

} // namespace
