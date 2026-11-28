#include "control_atomico_rw.h"
#include "monitor_rw.h"

#include <chrono>
#include <exception>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

thread_local int id_hebra = -1;

long leer_numero(const char* texto) {
    std::string numero = texto;
    if (numero.empty() || numero.find_first_not_of("0123456789") != std::string::npos) {
        throw std::invalid_argument("Los numeros deben ser enteros no negativos.");
    }
    return std::stol(numero);
}

void lectora(ControlRW& control, int id, long K, long dur_lec_us) {
    id_hebra = id;
    for (long i = 0; i < K; ++i) {
        control.entrar_lectura();
        // Aqui voy a leer el registro cuando agregue R2.
        if (dur_lec_us > 0) {
            std::this_thread::sleep_for(std::chrono::microseconds(dur_lec_us));
        }
        control.salir_lectura();
    }
}

void escritora(ControlRW& control, int id, long K, long dur_esc_us) {
    id_hebra = id;
    for (long i = 0; i < K; ++i) {
        control.entrar_escritura();
        // Aqui voy a actualizar el registro cuando agregue R2.
        if (dur_esc_us > 0) {
            std::this_thread::sleep_for(std::chrono::microseconds(dur_esc_us));
        }
        control.salir_escritura();
    }
}

int main(int argc, char* argv[]) {
    if (argc != 8 && argc != 9) {
        std::cerr << "Uso: ./rw <modo> <politica> <L> <E> <K> "
                     "<dur_lec_us> <dur_esc_us> [notraza]\n";
        return 1;
    }

    try {
        std::string modo = argv[1];
        std::string nombre_politica = argv[2];
        if (modo != "cond" && modo != "atomic") {
            throw std::invalid_argument("El modo debe ser cond o atomic.");
        }

        Politica politica;
        if (nombre_politica == "lectores") {
            politica = Politica::Lectores;
        } else if (nombre_politica == "escritores") {
            politica = Politica::Escritores;
        } else if (nombre_politica == "fifo") {
            politica = Politica::Fifo;
        } else {
            throw std::invalid_argument("La politica debe ser lectores, escritores o fifo.");
        }

        if (modo == "atomic" && politica != Politica::Escritores) {
            throw std::invalid_argument("El modo atomic solo admite la politica escritores.");
        }
        if (argc == 9 && std::string(argv[8]) != "notraza") {
            throw std::invalid_argument("El unico argumento opcional es notraza.");
        }
        bool traza_habilitada = (argc == 8);

        long L = leer_numero(argv[3]);
        long E = leer_numero(argv[4]);
        long K = leer_numero(argv[5]);
        long dur_lec_us = leer_numero(argv[6]);
        long dur_esc_us = leer_numero(argv[7]);

        if (L < 1 || E < 1 || L > 1000 || E > 1000 || L + E > 1000) {
            throw std::invalid_argument("L y E deben ser al menos 1, y su suma no puede superar 1000.");
        }
        if (K < 1) {
            throw std::invalid_argument("K debe ser al menos 1.");
        }

        // Uso divisiones para comprobar el limite sin desbordar al multiplicar.
        long maximo = std::numeric_limits<long>::max();
        if (K > maximo / (2 * E) || K > maximo / (L + E)) {
            throw std::invalid_argument("2EK y (L + E)K deben caber en un long.");
        }

        std::unique_ptr<ControlRW> control;
        if (modo == "cond") {
            auto monitor = std::make_unique<MonitorRW>(politica);
            monitor->configurar_traza(traza_habilitada);
            control = std::move(monitor);
        } else {
            control = std::make_unique<ControlAtomicoRW>();
        }

        std::vector<std::thread> hebras;
        hebras.reserve(L + E);
        bool creacion_ok = true;

        try {
            for (int i = 0; i < L; ++i) {
                hebras.emplace_back(lectora, std::ref(*control), i, K, dur_lec_us);
            }
            for (int i = 0; i < E; ++i) {
                hebras.emplace_back(escritora, std::ref(*control), static_cast<int>(L) + i,
                                    K, dur_esc_us);
            }
        } catch (const std::exception& error) {
            std::cerr << "No pude crear todas las hebras: " << error.what() << '\n';
            creacion_ok = false;
        }

        // Espero tambien a las que ya se crearon si alguna fallo.
        for (auto& hebra : hebras) {
            hebra.join();
        }
        if (!creacion_ok) {
            return 1;
        }

        std::cout << "Hebras finalizadas: " << hebras.size() << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
