#include "sampler.hpp"

#include <chrono>
#include <ctime>
#include <exception>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace chuspapulse::sampler {

Sampler::Sampler(
    std::vector<std::shared_ptr<chuspapulse::collectors::ICollector>> collectors,
    chuspapulse::storage::Storage& storage,
    int intervaloMs,
    SnapshotCallback onSnapshot)
    : collectors_(std::move(collectors)),
      storage_(storage),
      intervaloMs_(intervaloMs),
      onSnapshot_(std::move(onSnapshot)) {}

Sampler::~Sampler() {
    detener();
}

void Sampler::iniciar() {
    if (corriendo_) {
        return;
    }

    corriendo_ = true;

    // Thread encargado de ejecutar la recolección periódica de métricas.
    thread_ = std::thread([this]() {
        while (corriendo_) {

            chuspapulse::core::Snapshot snapshot;
            snapshot.timestamp = std::time(nullptr);

            for (const auto& collector : collectors_) {
                try {

                    auto metricas = collector->recolectar();

                    snapshot.metricas.insert(
                        snapshot.metricas.end(),
                        metricas.begin(),
                        metricas.end());

                } catch (const std::exception& e) {

                    std::cerr << "Error en collector: "
                              << e.what()
                              << std::endl;
                }
            }

            try {

                storage_.save(snapshot);

            } catch (const std::exception& e) {

                std::cerr << "Error al guardar snapshot: "
                          << e.what()
                          << std::endl;
            }
            
            if (onSnapshot_) {
                try {
                    onSnapshot_(snapshot);
                } catch (const std::exception& e) {
                    std::cerr << "Error al evaluar snapshot: "
                              << e.what()
                              << std::endl;
                }
            }

            // Espera hasta el siguiente ciclo. Si el intervalo cambia mientras
            // se espera (establecerIntervaloMs), el plazo se recalcula con el
            // nuevo valor a partir del mismo instante de referencia.
            const auto referencia = std::chrono::steady_clock::now();
            std::unique_lock<std::mutex> lock(mutex_);

            while (corriendo_) {
                const int actualMs = intervaloMs_.load();
                const auto limite =
                    referencia + std::chrono::milliseconds(actualMs);

                const bool desperto = cv_.wait_until(
                    lock,
                    limite,
                    [this, actualMs]() {
                        return !corriendo_ || intervaloMs_.load() != actualMs;
                    });

                if (!desperto) {
                    break; // Se cumplió el plazo: toca el siguiente ciclo.
                }
            }
        }
    });
}

void Sampler::detener() {
    if (!corriendo_) {
        return;
    }

    corriendo_ = false;

    cv_.notify_all();

    if (thread_.joinable()) {
        thread_.join();
    }
}

bool Sampler::corriendo() const {
    return corriendo_;
}

void Sampler::establecerIntervaloMs(int intervaloMs) {
    if (intervaloMs <= 0) {
        throw std::invalid_argument(
            "Sampler::establecerIntervaloMs: el intervalo debe ser positivo");
    }

    {
        // El valor se guarda con el mutex tomado para que el hilo de muestreo
        // no pierda el aviso entre evaluar la condición y quedarse esperando.
        std::lock_guard<std::mutex> lock(mutex_);
        intervaloMs_.store(intervaloMs);
    }

    cv_.notify_all();
}

int Sampler::intervaloMs() const {
    return intervaloMs_.load();
}

} // namespace chuspapulse::sampler
