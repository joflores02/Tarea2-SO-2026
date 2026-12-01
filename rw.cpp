#include "control_atomico_rw.h"
#include "monitor_rw.h"

#include <atomic>
#include <chrono>
#include <exception>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

thread_local int id_hebra = -1;

struct Diagnostico {
    std::atomic<int> lectoras_activas{0};
    std::atomic<int> escritoras_activas{0};
    std::atomic<int> max_lectoras{0};
    std::atomic<long> inconsistencias{0};
    std::atomic<long> violaciones_exclusion{0};
};

long leer_numero(const char* texto) {
    std::string numero = texto;
    if (numero.empty() || numero.find_first_not_of("0123456789") != std::string::npos) {
        throw std::invalid_argument("Los numeros deben ser enteros no negativos.");
    }
    return std::stol(numero);
}

void lectora(ControlRW& control, Registro& registro, Diagnostico& diagnostico,
             int id, long K, long dur_lec_us) {
    id_hebra = id;
    for (long i = 0; i < K; ++i) {
        control.entrar_lectura();

        // Estos contadores solo revisan lo que pasa despues de entrar.
        int activas = diagnostico.lectoras_activas.fetch_add(1) + 1;
        if (diagnostico.escritoras_activas.load() > 0) {
            ++diagnostico.violaciones_exclusion;
        }

        // Guardo el maximo sin perder actualizaciones de otras lectoras.
        int maximo = diagnostico.max_lectoras.load();
        while (activas > maximo &&
               !diagnostico.max_lectoras.compare_exchange_weak(maximo, activas)) {
        }

        long version = registro.version;
        long doble_version = registro.doble_version;
        if (doble_version != 2 * version) {
            ++diagnostico.inconsistencias;
        }
        if (dur_lec_us > 0) {
            std::this_thread::sleep_for(std::chrono::microseconds(dur_lec_us));
        }

        --diagnostico.lectoras_activas;
        control.salir_lectura();
    }
}

void escritora(ControlRW& control, Registro& registro, Diagnostico& diagnostico,
               int id, long K, long dur_esc_us) {
    id_hebra = id;
    for (long i = 0; i < K; ++i) {
        control.entrar_escritura();

        int anteriores = diagnostico.escritoras_activas.fetch_add(1);
        if (anteriores > 0 || diagnostico.lectoras_activas.load() > 0) {
            ++diagnostico.violaciones_exclusion;
        }

        ++registro.version;
        registro.doble_version = 2 * registro.version;
        if (dur_esc_us > 0) {
            std::this_thread::sleep_for(std::chrono::microseconds(dur_esc_us));
        }

        --diagnostico.escritoras_activas;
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

        Registro registro;
        Diagnostico diagnostico;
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
        std::vector<IntentosFallidos> intentos(L + E);
        bool creacion_ok = true;

        try {
            for (int i = 0; i < L; ++i) {
                hebras.emplace_back([&, i] {
                    lectora(*control, registro, diagnostico, i, K, dur_lec_us);
                    intentos[i] = ControlAtomicoRW::obtener_intentos();
                });
            }
            for (int i = 0; i < E; ++i) {
                int id = static_cast<int>(L) + i;
                hebras.emplace_back([&, id] {
                    escritora(*control, registro, diagnostico, id, K, dur_esc_us);
                    intentos[id] = ControlAtomicoRW::obtener_intentos();
                });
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

        // Reviso los resultados cuando todas las hebras terminaron.
        long version_esperada = E * K;
        bool correcto = registro.version == version_esperada &&
                        registro.doble_version == 2 * version_esperada &&
                        diagnostico.inconsistencias.load() == 0 &&
                        diagnostico.violaciones_exclusion.load() == 0 &&
                        diagnostico.lectoras_activas.load() == 0 &&
                        diagnostico.escritoras_activas.load() == 0;

        std::cout << "Hebras finalizadas: " << hebras.size() << '\n'
                  << "version_final=" << registro.version << '\n'
                  << "doble_version_final=" << registro.doble_version << '\n'
                  << "inconsistencias=" << diagnostico.inconsistencias.load() << '\n'
                  << "violaciones_exclusion=" << diagnostico.violaciones_exclusion.load() << '\n'
                  << "max_lectoras_simultaneas=" << diagnostico.max_lectoras.load() << '\n'
                  << "correcto=" << (correcto ? "SI" : "NO") << '\n';
        if (modo == "atomic") {
            IntentosFallidos total;
            for (const auto& hebra : intentos) {
                total.recurso_ocupado += hebra.recurso_ocupado;
                total.escritoras_esperando += hebra.escritoras_esperando;
                total.cas_fallido += hebra.cas_fallido;
            }
            std::cout << "fallos_recurso_ocupado=" << total.recurso_ocupado << '\n'
                      << "fallos_escritoras_esperando=" << total.escritoras_esperando << '\n'
                      << "fallos_cas=" << total.cas_fallido << '\n';
        }
        return correcto ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
