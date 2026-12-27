
#include <gtest/gtest.h>
#include <httplib.h>

#include <array>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "alertas/gestor_alertas.hpp"
#include "config/config.hpp"
#include "http/handler_alerts_history.hpp"
// handler_config.cpp no forma parte de este ejecutable de pruebas; se incluye
// directamente para probar handleConfig sin modificar tests/CMakeLists.txt.
#include "http/handler_config.cpp"

// Definidas en utils/signal_handler.cpp
void setupSignalHandler();
bool consume_reload_request();

// Test de integración para validar el endpoint /config
TEST(IntegrationConfigTest, GetConfigReturns200) {
    // Nota: Asumiendo que el entorno de pruebas levanta el servidor o se prueba de forma local
    httplib::Client cli("localhost", 8080);

    auto res = cli.Get("/config");

    ASSERT_TRUE(res != nullptr);
    EXPECT_EQ(res->status, 200);
    EXPECT_EQ(res->get_header_value("Content-Type"), "application/json");

    // Validar que la respuesta contenga los campos requeridos
    EXPECT_NE(res->body.find("interval_ms"), std::string::npos);
    EXPECT_NE(res->body.find("http_port"), std::string::npos);
    EXPECT_NE(res->body.find("log_level"), std::string::npos);
}

namespace {

namespace fs = std::filesystem;
using chuspapulse::config::cargar;
using chuspapulse::config::Config;
using chuspapulse::config::ErrorConfig;

constexpr std::array<const char *, 6> kVariablesEntorno = {
    "CHUSPAPULSE_SERVIDOR_HOST",
    "CHUSPAPULSE_SERVIDOR_PUERTO",
    "CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS",
    "CHUSPAPULSE_STORAGE_RUTA_DB",
    "CHUSPAPULSE_NIVEL_LOG",
    "CHUSPAPULSE_OUTPUT_FORMAT",
};

void definirVariable(const char *nombre, const char *valor) {
#ifdef _WIN32
  _putenv_s(nombre, valor);
#else
  setenv(nombre, valor, 1);
#endif
}

void borrarVariable(const char *nombre) {
#ifdef _WIN32
  _putenv_s(nombre, "");
#else
  unsetenv(nombre);
#endif
}

class IntegrationCargaConfigTest : public ::testing::Test {
protected:
  void SetUp() override {
    limpiarVariables();
    directorio_ = fs::temp_directory_path() /
                  (std::string("chuspapulse_config_") +
                   ::testing::UnitTest::GetInstance()
                       ->current_test_info()
                       ->name());
    fs::create_directories(directorio_);
  }

  void TearDown() override {
    limpiarVariables();
    fs::remove_all(directorio_);
  }

  std::string escribirArchivo(const std::string &contenido) const {
    const fs::path ruta = directorio_ / "config.toml";
    std::ofstream archivo(ruta);
    archivo << contenido;
    return ruta.string();
  }

  std::string rutaInexistente() const {
    return (directorio_ / "no_existe.toml").string();
  }

  fs::path directorio_;

private:
  static void limpiarVariables() {
    for (const char *nombre : kVariablesEntorno) {
      borrarVariable(nombre);
    }
  }
};

const char *const kTomlValido = R"(nivel_log = "debug"
output_format = "csv"

[servidor]
host = "127.0.0.1"
puerto = 9090

[sampler]
intervalo_segundos = 30

[storage]
ruta_db = "desde_toml.db"
)";

} // namespace

TEST_F(IntegrationCargaConfigTest, RutaInexistenteCargaValoresPorDefecto) {
  const Config cfg = cargar(rutaInexistente());

  EXPECT_EQ(cfg.servidor.host, "0.0.0.0");
  EXPECT_EQ(cfg.servidor.puerto, 8080);
  EXPECT_EQ(cfg.sampler.intervalo_segundos, 10);
  EXPECT_EQ(cfg.storage.ruta_db, "chuspapulse.db");
  EXPECT_EQ(cfg.nivel_log, "info");
  EXPECT_EQ(cfg.output_format, "json");
}

TEST_F(IntegrationCargaConfigTest, RutaInexistenteAplicaVariablesDeEntorno) {
  definirVariable("CHUSPAPULSE_STORAGE_RUTA_DB", "desde_env.db");
  definirVariable("CHUSPAPULSE_OUTPUT_FORMAT", "prometheus");

  const Config cfg = cargar(rutaInexistente());

  EXPECT_EQ(cfg.storage.ruta_db, "desde_env.db");
  EXPECT_EQ(cfg.output_format, "prometheus");
  EXPECT_EQ(cfg.servidor.puerto, 8080);
}

TEST_F(IntegrationCargaConfigTest, ArchivoValidoCargaValoresDelToml) {
  const Config cfg = cargar(escribirArchivo(kTomlValido));

  EXPECT_EQ(cfg.servidor.host, "127.0.0.1");
  EXPECT_EQ(cfg.servidor.puerto, 9090);
  EXPECT_EQ(cfg.sampler.intervalo_segundos, 30);
  EXPECT_EQ(cfg.storage.ruta_db, "desde_toml.db");
  EXPECT_EQ(cfg.nivel_log, "debug");
  EXPECT_EQ(cfg.output_format, "csv");
}

TEST_F(IntegrationCargaConfigTest, ClavesAusentesUsanValoresPorDefecto) {
  const Config cfg = cargar(escribirArchivo("[servidor]\npuerto = 9090\n"));

  EXPECT_EQ(cfg.servidor.puerto, 9090);
  EXPECT_EQ(cfg.servidor.host, "0.0.0.0");
  EXPECT_EQ(cfg.sampler.intervalo_segundos, 10);
  EXPECT_EQ(cfg.nivel_log, "info");
}

TEST_F(IntegrationCargaConfigTest, VariablesDeEntornoSobrescribenElToml) {
  definirVariable("CHUSPAPULSE_SERVIDOR_HOST", "10.0.0.1");
  definirVariable("CHUSPAPULSE_SERVIDOR_PUERTO", "7070");
  definirVariable("CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS", "60");
  definirVariable("CHUSPAPULSE_NIVEL_LOG", "warn");

  const Config cfg = cargar(escribirArchivo(kTomlValido));

  EXPECT_EQ(cfg.servidor.host, "10.0.0.1");
  EXPECT_EQ(cfg.servidor.puerto, 7070);
  EXPECT_EQ(cfg.sampler.intervalo_segundos, 60);
  EXPECT_EQ(cfg.nivel_log, "warn");
  EXPECT_EQ(cfg.storage.ruta_db, "desde_toml.db");
  EXPECT_EQ(cfg.output_format, "csv");
}

TEST_F(IntegrationCargaConfigTest, TomlMalFormadoLanzaErrorConfig) {
  const std::string ruta = escribirArchivo("[servidor\npuerto = \n");

  EXPECT_THROW(cargar(ruta), ErrorConfig);
}

TEST_F(IntegrationCargaConfigTest, NivelLogNoPermitidoLanzaInvalidArgument) {
  const std::string ruta = escribirArchivo("nivel_log = \"verbose\"\n");

  EXPECT_THROW(cargar(ruta), ErrorConfig);
}

// Pruebas de límites y valores inválidos de los umbrales.

TEST_F(IntegrationCargaConfigTest, UmbralesNegativosLanzanInvalidArgument) {
  const std::string rutaCpu = escribirArchivo(
      "[umbrales]\ncpu_max = -1.0\n");

  EXPECT_THROW(cargar(rutaCpu), ErrorConfig);

  const std::string rutaRam = escribirArchivo(
      "[umbrales]\nram_max = -1.0\n");

  EXPECT_THROW(cargar(rutaRam), ErrorConfig);

  const std::string rutaDisco = escribirArchivo(
      "[umbrales]\ndisco_max = -1.0\n");

  EXPECT_THROW(cargar(rutaDisco), ErrorConfig);
}

TEST_F(IntegrationCargaConfigTest, UmbralesMayoresA100LanzanInvalidArgument) {
  const std::string rutaCpu = escribirArchivo(
      "[umbrales]\ncpu_max = 100.1\n");

  EXPECT_THROW(cargar(rutaCpu), ErrorConfig);

  const std::string rutaRam = escribirArchivo(
      "[umbrales]\nram_max = 100.1\n");

  EXPECT_THROW(cargar(rutaRam), ErrorConfig);

  const std::string rutaDisco = escribirArchivo(
      "[umbrales]\ndisco_max = 100.1\n");

  EXPECT_THROW(cargar(rutaDisco), ErrorConfig);
}

TEST_F(IntegrationCargaConfigTest, UmbralesEnLimiteInferiorSeAceptan) {
  const std::string ruta = escribirArchivo(
      "[umbrales]\n"
      "cpu_max = 0.0\n"
      "ram_max = 0.0\n"
      "disco_max = 0.0\n");

  const Config cfg = cargar(ruta);

  EXPECT_DOUBLE_EQ(cfg.umbrales.cpu_max, 0.0);
  EXPECT_DOUBLE_EQ(cfg.umbrales.ram_max, 0.0);
  EXPECT_DOUBLE_EQ(cfg.umbrales.disco_max, 0.0);
}

TEST_F(IntegrationCargaConfigTest, UmbralesEnLimiteSuperiorSeAceptan) {
  const std::string ruta = escribirArchivo(
      "[umbrales]\n"
      "cpu_max = 100.0\n"
      "ram_max = 100.0\n"
      "disco_max = 100.0\n");

  const Config cfg = cargar(ruta);

  EXPECT_DOUBLE_EQ(cfg.umbrales.cpu_max, 100.0);
  EXPECT_DOUBLE_EQ(cfg.umbrales.ram_max, 100.0);
  EXPECT_DOUBLE_EQ(cfg.umbrales.disco_max, 100.0);
}

// Pruebas de valores inválidos del intervalo del sampler.

TEST_F(IntegrationCargaConfigTest, IntervaloCeroLanzaInvalidArgument) {
  const std::string ruta = escribirArchivo(
      "[sampler]\nintervalo_segundos = 0\n");

  EXPECT_THROW(cargar(ruta), ErrorConfig);
}

TEST_F(IntegrationCargaConfigTest, IntervaloNegativoLanzaInvalidArgument) {
  const std::string ruta = escribirArchivo(
      "[sampler]\nintervalo_segundos = -1\n");

  EXPECT_THROW(cargar(ruta), ErrorConfig);
}

// Pruebas de límites del puerto del servidor.

TEST_F(IntegrationCargaConfigTest, PuertoCeroLanzaInvalidArgument) {
  const std::string ruta = escribirArchivo(
      "[servidor]\npuerto = 0\n");

  EXPECT_THROW(cargar(ruta), ErrorConfig);
}

TEST_F(IntegrationCargaConfigTest, PuertoMayorA65535LanzaInvalidArgument) {
  const std::string ruta = escribirArchivo(
      "[servidor]\npuerto = 65536\n");

  EXPECT_THROW(cargar(ruta), ErrorConfig);
}

TEST_F(IntegrationCargaConfigTest, PuertoEnLimiteInferiorSeAcepta) {
  const std::string ruta = escribirArchivo(
      "[servidor]\npuerto = 1\n");

  const Config cfg = cargar(ruta);

  EXPECT_EQ(cfg.servidor.puerto, 1);
}

TEST_F(IntegrationCargaConfigTest, PuertoEnLimiteSuperiorSeAcepta) {
  const std::string ruta = escribirArchivo(
      "[servidor]\npuerto = 65535\n");

  const Config cfg = cargar(ruta);

  EXPECT_EQ(cfg.servidor.puerto, 65535);
}

// Pruebas de valores inválidos mediante variables de entorno.

TEST_F(IntegrationCargaConfigTest, PuertoInvalidoEnVariableEntornoLanzaError) {
  definirVariable("CHUSPAPULSE_SERVIDOR_PUERTO", "65536");

  EXPECT_THROW(cargar(rutaInexistente()), ErrorConfig);
}

TEST_F(IntegrationCargaConfigTest, IntervaloCeroEnVariableEntornoLanzaError) {
  definirVariable("CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS", "0");

  EXPECT_THROW(cargar(escribirArchivo(kTomlValido)),
               ErrorConfig);
}

TEST_F(IntegrationCargaConfigTest, IntervaloNegativoEnVariableEntornoLanzaError) {
  definirVariable("CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS", "-5");

  EXPECT_THROW(cargar(escribirArchivo(kTomlValido)),
               ErrorConfig);
}

// Pruebas de recarga de configuración.

TEST_F(IntegrationCargaConfigTest, RecargarArchivoValidoActualizaLaConfiguracion) {
  Config cfg = chuspapulse::config::porDefecto();
  const std::string ruta = escribirArchivo(kTomlValido);
  std::string error;

  EXPECT_TRUE(chuspapulse::config::recargar(ruta, cfg, error));
  EXPECT_TRUE(error.empty());
  EXPECT_EQ(cfg.servidor.puerto, 9090);
  EXPECT_EQ(cfg.nivel_log, "debug");
  EXPECT_EQ(cfg.storage.ruta_db, "desde_toml.db");
}

TEST_F(IntegrationCargaConfigTest, RecargarTomlMalFormadoConservaLaConfiguracion) {
  Config cfg = cargar(escribirArchivo(kTomlValido));
  const Config anterior = cfg;
  const std::string ruta = escribirArchivo("[servidor\npuerto = \n");
  std::string error;

  EXPECT_FALSE(chuspapulse::config::recargar(ruta, cfg, error));
  EXPECT_FALSE(error.empty());
  EXPECT_TRUE(chuspapulse::config::camposModificados(anterior, cfg).empty());
}

TEST_F(IntegrationCargaConfigTest, RecargarValorInvalidoConservaLaConfiguracion) {
  Config cfg = cargar(escribirArchivo(kTomlValido));
  const Config anterior = cfg;
  const std::string ruta = escribirArchivo("[servidor]\npuerto = 70000\n");
  std::string error;

  EXPECT_FALSE(chuspapulse::config::recargar(ruta, cfg, error));
  EXPECT_NE(error.find("puerto"), std::string::npos);
  EXPECT_TRUE(chuspapulse::config::camposModificados(anterior, cfg).empty());
}

TEST_F(IntegrationCargaConfigTest, RecargarArchivoInexistenteConservaLaConfiguracion) {
  Config cfg = cargar(escribirArchivo(kTomlValido));
  const Config anterior = cfg;
  std::string error;

  EXPECT_FALSE(chuspapulse::config::recargar(rutaInexistente(), cfg, error));
  EXPECT_NE(error.find("no existe"), std::string::npos);
  EXPECT_TRUE(chuspapulse::config::camposModificados(anterior, cfg).empty());
}

TEST_F(IntegrationCargaConfigTest, CamposModificadosIndicaLosCambios) {
  const Config antes = chuspapulse::config::porDefecto();
  const Config despues = cargar(escribirArchivo(kTomlValido));

  const std::vector<std::string> esperado = {
      "servidor.host",   "servidor.puerto", "sampler.intervalo_segundos",
      "storage.ruta_db", "nivel_log",       "output_format",
  };

  EXPECT_EQ(chuspapulse::config::camposModificados(antes, despues), esperado);
  EXPECT_TRUE(chuspapulse::config::camposModificados(antes, antes).empty());
}

TEST(SenalRecargaTest, SighupSolicitaRecargaSinTerminarElProceso) {
#ifdef SIGHUP
  setupSignalHandler();
  consume_reload_request();

  ASSERT_EQ(std::raise(SIGHUP), 0);

  EXPECT_TRUE(consume_reload_request());
  EXPECT_FALSE(consume_reload_request());
#else
  GTEST_SKIP() << "La plataforma no tiene SIGHUP";
#endif
}

// Errores de /alerts/history: 400 para entradas invalidas, 200 para validas.

class IntegrationAlertsHistoryErroresTest : public ::testing::Test {
protected:
  httplib::Server servidor_;
  chuspapulse::alertas::GestorAlertas gestor_;
  std::thread hilo_;
  int puerto_ = 0;

  void SetUp() override {
    chuspapulse::http::registrarAlertsHistory(servidor_, gestor_);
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

  httplib::Result get(const std::string &ruta) {
    httplib::Client cliente("127.0.0.1", puerto_);
    return cliente.Get(ruta);
  }

  void esperarError400(const std::string &ruta, const std::string &mensaje) {
    auto res = get(ruta);
    ASSERT_TRUE(res) << ruta;
    EXPECT_EQ(res->status, 400) << ruta;
    EXPECT_EQ(res->get_header_value("Content-Type"), "application/json");
    EXPECT_EQ(res->body, "{\"error\":\"parametro invalido: " + mensaje + "\"}")
        << ruta;
  }
};

TEST_F(IntegrationAlertsHistoryErroresTest, ParametrosValidosDevuelven200) {
  auto res = get("/alerts/history?limite=10&offset=0");

  ASSERT_TRUE(res);
  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "[]");
}

TEST_F(IntegrationAlertsHistoryErroresTest, LimiteNoNumericoDevuelve400) {
  esperarError400("/alerts/history?limite=abc",
                  "limite debe ser un entero entre 1 y 1000");
}

TEST_F(IntegrationAlertsHistoryErroresTest, LimiteConCaracteresSobrantesDevuelve400) {
  esperarError400("/alerts/history?limite=10abc",
                  "limite debe ser un entero entre 1 y 1000");
}

TEST_F(IntegrationAlertsHistoryErroresTest, LimiteFueraDeRangoDevuelve400) {
  esperarError400("/alerts/history?limite=0",
                  "limite debe ser un entero entre 1 y 1000");
  esperarError400("/alerts/history?limite=1001",
                  "limite debe ser un entero entre 1 y 1000");
}

TEST_F(IntegrationAlertsHistoryErroresTest, OffsetInvalidoDevuelve400) {
  esperarError400("/alerts/history?offset=-1",
                  "offset debe ser un entero mayor o igual a 0");
  esperarError400("/alerts/history?offset=x",
                  "offset debe ser un entero mayor o igual a 0");
}

// GET /config: 200 con JSON valido, 400 ante parametros y 500 ante errores
// internos. La ruta replica la logica registrada en src/main.cpp para poder
// probar los codigos de estado sin levantar el agente completo.

class IntegrationConfigRutaTest : public ::testing::Test {
protected:
  using Generador = std::function<std::string(const Config &)>;

  httplib::Server servidor_;
  std::thread hilo_;
  int puerto_ = 0;
  Config cfg_ = chuspapulse::config::porDefecto();

  void iniciar(Generador generador = [](const Config &c) {
    return chuspapulse::http::handleConfig(c);
  }) {
    servidor_.Get("/config", [this, generador](const httplib::Request &req,
                                               httplib::Response &res) {
      if (!req.params.empty()) {
        res.status = 400;
        res.set_content(R"({"error":"parametros no soportados"})",
                        "application/json");
        return;
      }

      try {
        res.set_content(generador(cfg_), "application/json");
      } catch (...) {
        res.status = 500;
        res.set_content(R"({"error":"error interno"})", "application/json");
      }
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

  httplib::Result get(const std::string &ruta) {
    httplib::Client cliente("127.0.0.1", puerto_);
    return cliente.Get(ruta);
  }

  void esperarError400(const std::string &ruta) {
    auto res = get(ruta);
    ASSERT_TRUE(res) << ruta;
    EXPECT_EQ(res->status, 400) << ruta;
    EXPECT_EQ(res->get_header_value("Content-Type"), "application/json")
        << ruta;
    EXPECT_EQ(res->body, R"({"error":"parametros no soportados"})") << ruta;
    EXPECT_FALSE(nlohmann::json::parse(res->body, nullptr, false).is_discarded())
        << ruta;
  }
};

TEST_F(IntegrationConfigRutaTest, SolicitudValidaDevuelve200ConJsonBienFormado) {
  cfg_.servidor.puerto = 9090;
  cfg_.sampler.intervalo_segundos = 30;
  cfg_.nivel_log = "debug";
  cfg_.output_format = "csv";
  iniciar();

  auto res = get("/config");

  ASSERT_TRUE(res);
  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->get_header_value("Content-Type"), "application/json");

  const auto json = nlohmann::json::parse(res->body, nullptr, false);
  ASSERT_FALSE(json.is_discarded()) << res->body;
  EXPECT_EQ(json.at("interval_ms"), 30000);
  EXPECT_EQ(json.at("http_port"), 9090);
  EXPECT_EQ(json.at("log_level"), "debug");
  EXPECT_EQ(json.at("output_format"), "csv");
  EXPECT_EQ(json.at("version"), chuspapulse::APP_VERSION);
  EXPECT_EQ(json.size(), 5u);
}

TEST_F(IntegrationConfigRutaTest, NoExponeCamposSensibles) {
  cfg_.storage.ruta_db = "ruta/secreta/datos.db";
  iniciar();

  auto res = get("/config");

  ASSERT_TRUE(res);
  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body.find("secreta"), std::string::npos);
  EXPECT_EQ(res->body.find("ruta_db"), std::string::npos);
  EXPECT_EQ(res->body.find("host"), std::string::npos);
}

TEST_F(IntegrationConfigRutaTest, ParametrosNoSoportadosDevuelven400) {
  iniciar();

  esperarError400("/config?x=1");
  esperarError400("/config?format=json");
  esperarError400("/config?x");
  esperarError400("/config?a=1&b=2");
}

TEST_F(IntegrationConfigRutaTest, RutaDesconocidaDevuelve404) {
  iniciar();

  auto res = get("/config/otro");

  ASSERT_TRUE(res);
  EXPECT_EQ(res->status, 404);
}

TEST_F(IntegrationConfigRutaTest, ErrorInternoDevuelve500SinExponerDetalles) {
  iniciar([](const Config &) -> std::string {
    throw std::runtime_error("detalle interno: /ruta/privada/clave");
  });

  auto res = get("/config");

  ASSERT_TRUE(res);
  EXPECT_EQ(res->status, 500);
  EXPECT_EQ(res->get_header_value("Content-Type"), "application/json");
  EXPECT_EQ(res->body, R"({"error":"error interno"})");
  EXPECT_EQ(res->body.find("privada"), std::string::npos);
  EXPECT_FALSE(nlohmann::json::parse(res->body, nullptr, false).is_discarded());
}

TEST(HandleConfigTest, CaracteresDeControlYComillasProducenJsonBienFormado) {
  Config cfg = chuspapulse::config::porDefecto();
  cfg.nivel_log = "a\"b\\c\n\t\r\x01\x1f";
  cfg.output_format.assign("x\0y", 3);  // incluye un NUL embebido

  const std::string cuerpo = chuspapulse::http::handleConfig(cfg);

  const auto json = nlohmann::json::parse(cuerpo, nullptr, false);
  ASSERT_FALSE(json.is_discarded()) << cuerpo;
  EXPECT_EQ(json.at("log_level").get<std::string>(), cfg.nivel_log);
  EXPECT_EQ(json.at("output_format").get<std::string>(), cfg.output_format);
  for (const char c : cuerpo) {
    EXPECT_GE(static_cast<unsigned char>(c), 0x20u)
        << "caracter de control sin escapar en el cuerpo";
  }
}

TEST(HandleConfigTest, Utf8InvalidoSeReemplazaYElJsonSigueSiendoValido) {
  Config cfg = chuspapulse::config::porDefecto();
  cfg.nivel_log = "info\xC3\x28";

  const std::string cuerpo = chuspapulse::http::handleConfig(cfg);

  EXPECT_FALSE(nlohmann::json::parse(cuerpo, nullptr, false).is_discarded())
      << cuerpo;
}

TEST(HandleConfigTest, IntervaloGrandeNoDesbordaElEntero) {
  Config cfg = chuspapulse::config::porDefecto();
  cfg.sampler.intervalo_segundos = 3000000;  // 3.000.000 s > INT_MAX / 1000

  const auto json =
      nlohmann::json::parse(chuspapulse::http::handleConfig(cfg));

  EXPECT_EQ(json.at("interval_ms").get<long long>(), 3000000000LL);
}

TEST(HandleConfigTest, IntervaloExtremoSeSaturaSinValorNegativo) {
  Config cfg = chuspapulse::config::porDefecto();
  cfg.sampler.intervalo_segundos = std::numeric_limits<std::int64_t>::max();

  const auto json =
      nlohmann::json::parse(chuspapulse::http::handleConfig(cfg));

  EXPECT_EQ(json.at("interval_ms").get<long long>(),
            std::numeric_limits<long long>::max());
}
