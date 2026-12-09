#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "collectors/cpu/cpu_usage.hpp"
#include "collectors/error_recoleccion.hpp"
#include "platform/linux/collector_cpu.hpp"

namespace fs = std::filesystem;

namespace {

// Escribe un /proc/stat simulado: linea agregada + una linea por core.
void escribirStat(const std::string& ruta, std::uint64_t user,
                  std::uint64_t idle, int cores = 2) {
    std::ofstream out(ruta);
    out << "cpu  " << user << " 0 0 " << idle << " 0 0 0 0\n";
    for (int i = 0; i < cores; ++i) {
        out << "cpu" << i << " " << user << " 0 0 " << idle << " 0 0 0 0\n";
    }
    out << "intr 0\n";
}

double valorDe(const std::vector<chuspapulse::core::Metrica>& metricas,
               const std::string& nombre) {
    for (const auto& m : metricas) {
        if (m.nombre == nombre) return m.valor;
    }
    ADD_FAILURE() << "no se encontro la metrica " << nombre;
    return -1.0;
}

} // namespace

class CollectorCpuTest : public ::testing::Test {
protected:
    std::string ruta_;

    void SetUp() override {
        ruta_ = std::string(::testing::UnitTest::GetInstance()
                                ->current_test_info()->name()) + "_stat.txt";
    }

    void TearDown() override {
        std::error_code ignorado;
        fs::remove(ruta_, ignorado);
    }
};

TEST_F(CollectorCpuTest, PrimeraMuestraDevuelveCeroYCuentaCores) {
    escribirStat(ruta_, 100, 900, 4);
    chuspapulse::collectors::CollectorCPU colector(ruta_);

    const auto metricas = colector.recolectar();

    EXPECT_DOUBLE_EQ(valorDe(metricas, "cpu.usage"), 0.0);
    EXPECT_DOUBLE_EQ(valorDe(metricas, "cpu.cores"), 4.0);
}

TEST_F(CollectorCpuTest, SegundaMuestraUsaElDeltaEntreLecturas) {
    chuspapulse::collectors::CollectorCPU colector(ruta_);

    escribirStat(ruta_, 100, 900);
    colector.recolectar();

    // total +600, idle +300 -> 50 %
    escribirStat(ruta_, 400, 1200);
    const auto metricas = colector.recolectar();

    EXPECT_DOUBLE_EQ(valorDe(metricas, "cpu.usage"), 50.0);
}

TEST_F(CollectorCpuTest, SoloTiempoOciosoDaCeroPorCiento) {
    chuspapulse::collectors::CollectorCPU colector(ruta_);

    escribirStat(ruta_, 100, 900);
    colector.recolectar();
    escribirStat(ruta_, 100, 1500);

    EXPECT_DOUBLE_EQ(valorDe(colector.recolectar(), "cpu.usage"), 0.0);
}

TEST_F(CollectorCpuTest, SinTiempoOciosoDaCienPorCiento) {
    chuspapulse::collectors::CollectorCPU colector(ruta_);

    escribirStat(ruta_, 100, 900);
    colector.recolectar();
    escribirStat(ruta_, 700, 900);

    EXPECT_DOUBLE_EQ(valorDe(colector.recolectar(), "cpu.usage"), 100.0);
}

TEST_F(CollectorCpuTest, SinCambiosEntreMuestrasDaCero) {
    chuspapulse::collectors::CollectorCPU colector(ruta_);

    escribirStat(ruta_, 100, 900);
    colector.recolectar();

    EXPECT_DOUBLE_EQ(valorDe(colector.recolectar(), "cpu.usage"), 0.0);
}

TEST_F(CollectorCpuTest, ContadoresQueRetrocedenDanCero) {
    chuspapulse::collectors::CollectorCPU colector(ruta_);

    escribirStat(ruta_, 500, 1500);
    colector.recolectar();
    escribirStat(ruta_, 100, 900);

    EXPECT_DOUBLE_EQ(valorDe(colector.recolectar(), "cpu.usage"), 0.0);
}

TEST_F(CollectorCpuTest, RecolectarNoDuerme) {
    escribirStat(ruta_, 100, 900);
    chuspapulse::collectors::CollectorCPU colector(ruta_);

    const auto inicio = std::chrono::steady_clock::now();
    colector.recolectar();
    colector.recolectar();
    const auto transcurrido = std::chrono::steady_clock::now() - inicio;

    // Antes cada llamada dormia 120 ms.
    EXPECT_LT(std::chrono::duration_cast<std::chrono::milliseconds>(transcurrido)
                  .count(),
              100);
}

TEST_F(CollectorCpuTest, ArchivoInexistenteLanzaErrorRecoleccion) {
    chuspapulse::collectors::CollectorCPU colector("no_existe_stat_1828.txt");

    EXPECT_THROW(colector.recolectar(),
                 chuspapulse::collectors::ErrorRecoleccion);
}

TEST(CalcularUsoCpuTest, UsaElDeltaEntreDosMuestras) {
    ContadoresCPU a;
    a.usuario = 100;
    a.ocioso = 900;
    ContadoresCPU b;
    b.usuario = 400;
    b.ocioso = 1200;

    EXPECT_DOUBLE_EQ(CalcularUsoCPU(a, b), 50.0);
}

TEST(CalcularUsoCpuTest, MuestrasIgualesDanCero) {
    ContadoresCPU a;
    a.usuario = 100;
    a.ocioso = 900;

    EXPECT_DOUBLE_EQ(CalcularUsoCPU(a, a), 0.0);
}

TEST(CalcularUsoCpuTest, ContadoresQueRetrocedenDanCero) {
    ContadoresCPU a;
    a.usuario = 500;
    a.ocioso = 1500;
    ContadoresCPU b;
    b.usuario = 100;
    b.ocioso = 900;

    EXPECT_DOUBLE_EQ(CalcularUsoCPU(a, b), 0.0);
}

TEST(CalcularUsoCpuTest, TodoElDeltaEnOciosoDaCero) {
    ContadoresCPU a;
    ContadoresCPU b;
    b.ocioso = 1000;
    b.espera_io = 500;

    EXPECT_DOUBLE_EQ(CalcularUsoCPU(a, b), 0.0);
}

TEST(CalcularUsoCpuTest, SinTiempoOciosoDaCienPorCiento) {
    ContadoresCPU a;
    ContadoresCPU b;
    b.usuario = 800;
    b.sistema = 200;

    EXPECT_DOUBLE_EQ(CalcularUsoCPU(a, b), 100.0);
}

TEST(CalcularUsoCpuTest, DeltaOciosoMayorQueElTotalDaCero) {
    // El total sube 100, pero el ocioso sube 500: es inconsistente.
    ContadoresCPU a;
    a.usuario = 1000;
    a.ocioso = 1000;
    ContadoresCPU b;
    b.usuario = 0;
    b.sistema = 0;
    b.ocioso = 1500;
    b.espera_io = 0;
    b.nice = 600;

    EXPECT_DOUBLE_EQ(CalcularUsoCPU(a, b), 0.0);
}
