#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "collectors/icollector.hpp"
#include "core/types.hpp"
#include "sampler/sampler.hpp"
#include "storage/storage.hpp"

// El target test_sampler_intervalo solo enlaza sampler.cpp, storage.cpp y
// schema.cpp. El colector de prueba cuenta cuantas veces lo invoca el sampler.

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {

class ColectorContador : public chuspapulse::collectors::ICollector {
public:
    explicit ColectorContador(std::shared_ptr<std::atomic<int>> llamadas)
        : llamadas_(std::move(llamadas)) {}

    std::string nombre() const override { return "contador"; }

    std::vector<chuspapulse::core::Metrica> recolectar() override {
        ++(*llamadas_);
        return {};
    }

private:
    std::shared_ptr<std::atomic<int>> llamadas_;
};

// Espera hasta que se cumpla la condicion o venza el plazo.
template <typename Condicion>
bool esperarHasta(std::chrono::milliseconds plazo, Condicion condicion) {
    const auto limite = std::chrono::steady_clock::now() + plazo;
    while (std::chrono::steady_clock::now() < limite) {
        if (condicion()) return true;
        std::this_thread::sleep_for(5ms);
    }
    return condicion();
}

class SamplerIntervaloTest : public ::testing::Test {
protected:
    void SetUp() override {
        llamadas_ = std::make_shared<std::atomic<int>>(0);
        rutaDb_ = (fs::temp_directory_path() /
                   ("test_sampler_intervalo_" +
                    std::to_string(std::chrono::steady_clock::now()
                                       .time_since_epoch().count()) + ".db")).string();
        storage_ = std::make_unique<chuspapulse::storage::Storage>(rutaDb_);
    }

    void TearDown() override {
        storage_.reset();
        std::error_code ec;
        fs::remove(rutaDb_, ec);
    }

    std::unique_ptr<chuspapulse::sampler::Sampler> crearSampler(int intervaloMs) {
        std::vector<std::shared_ptr<chuspapulse::collectors::ICollector>> colectores{
            std::make_shared<ColectorContador>(llamadas_)};
        return std::make_unique<chuspapulse::sampler::Sampler>(
            colectores, *storage_, intervaloMs);
    }

    std::shared_ptr<std::atomic<int>> llamadas_;
    std::string rutaDb_;
    std::unique_ptr<chuspapulse::storage::Storage> storage_;
};

} // namespace

TEST_F(SamplerIntervaloTest, AcortarIntervaloSeAplicaSinEsperarElPlazoAnterior) {
    auto sampler = crearSampler(60000);
    sampler->iniciar();

    // La primera muestra se toma al iniciar; despues el sampler espera 60 s.
    ASSERT_TRUE(esperarHasta(2000ms, [&] { return llamadas_->load() >= 1; }));

    sampler->establecerIntervaloMs(20);

    EXPECT_EQ(sampler->intervaloMs(), 20);
    // Sin el cambio en caliente solo habria una muestra en toda la prueba.
    EXPECT_TRUE(esperarHasta(3000ms, [&] { return llamadas_->load() >= 10; }));

    sampler->detener();
}

TEST_F(SamplerIntervaloTest, AlargarIntervaloReduceElRitmoDeMuestreo) {
    auto sampler = crearSampler(20);
    sampler->iniciar();

    ASSERT_TRUE(esperarHasta(2000ms, [&] { return llamadas_->load() >= 3; }));

    sampler->establecerIntervaloMs(60000);
    // Deja terminar un ciclo que ya estuviera en curso.
    std::this_thread::sleep_for(100ms);
    const int antes = llamadas_->load();

    std::this_thread::sleep_for(400ms);
    EXPECT_EQ(llamadas_->load(), antes);

    sampler->detener();
}

TEST_F(SamplerIntervaloTest, IntervaloNoPositivoSeRechazaYSeConservaElAnterior) {
    auto sampler = crearSampler(500);

    EXPECT_THROW(sampler->establecerIntervaloMs(0), std::invalid_argument);
    EXPECT_THROW(sampler->establecerIntervaloMs(-10), std::invalid_argument);
    EXPECT_EQ(sampler->intervaloMs(), 500);
}

TEST_F(SamplerIntervaloTest, DetenerDespiertaUnaEsperaLarga) {
    auto sampler = crearSampler(60000);
    sampler->iniciar();
    ASSERT_TRUE(esperarHasta(2000ms, [&] { return llamadas_->load() >= 1; }));

    const auto inicio = std::chrono::steady_clock::now();
    sampler->detener();
    const auto duracion = std::chrono::steady_clock::now() - inicio;

    EXPECT_LT(duracion, 2000ms);
    EXPECT_FALSE(sampler->corriendo());
}
