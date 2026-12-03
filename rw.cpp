// Script complementario. Es una version reducida de E1 para obtener algunas evidencias de las trazas

#include "control_atomico_rw.h"
#include "monitor_rw.h"
#include "verificador.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <time.h>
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

struct EstadisticasEspera {
    double total_us = 0;
    double maximo_us = 0;
};

void registrar_espera(EstadisticasEspera& espera,
                      std::chrono::steady_clock::duration duracion) {
    double microsegundos = std::chrono::duration<double, std::micro>(duracion).count();
    espera.total_us += microsegundos;
    if (microsegundos > espera.maximo_us) {
        espera.maximo_us = microsegundos;
    }
}

long leer_numero(const char* texto) {
    std::string numero = texto;
    if (numero.empty() || numero.find_first_not_of("0123456789") != std::string::npos) {
        throw std::invalid_argument("Los numeros deben ser enteros no negativos.");
    }
    return std::stol(numero);
}

void lectora(ControlRW& control, Registro& registro, Diagnostico& diagnostico,
             EstadisticasEspera& espera, int id, long K, long dur_lec_us) {
    id_hebra = id;
    for (long i = 0; i < K; ++i) {
        auto inicio = std::chrono::steady_clock::now();
        control.entrar_lectura();
        auto fin = std::chrono::steady_clock::now();
        registrar_espera(espera, fin - inicio);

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
               EstadisticasEspera& espera, int id, long K, long dur_esc_us) {
    id_hebra = id;
    for (long i = 0; i < K; ++i) {
        auto inicio = std::chrono::steady_clock::now();
        control.entrar_escritura();
        auto fin = std::chrono::steady_clock::now();
        registrar_espera(espera, fin - inicio);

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
        std::vector<EstadisticasEspera> esperas(L + E);
        bool creacion_ok = true;

        // La misma region incluye la creacion y la espera de todas las hebras.
        timespec cpu_inicio{};
        if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpu_inicio) != 0) {
            throw std::runtime_error("No se pudo medir el tiempo de CPU.");
        }
        auto inicio = std::chrono::steady_clock::now();

        try {
            for (int i = 0; i < L; ++i) {
                hebras.emplace_back([&, i] {
                    lectora(*control, registro, diagnostico, esperas[i], i, K, dur_lec_us);
                    intentos[i] = ControlAtomicoRW::obtener_intentos();
                });
            }
            for (int i = 0; i < E; ++i) {
                int id = static_cast<int>(L) + i;
                hebras.emplace_back([&, id] {
                    escritora(*control, registro, diagnostico, esperas[id], id, K, dur_esc_us);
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
        auto fin = std::chrono::steady_clock::now();
        timespec cpu_fin{};
        if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpu_fin) != 0) {
            throw std::runtime_error("No se pudo medir el tiempo de CPU.");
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

        // Verifico la politica despues de los join() y fuera de la medicion.
        bool verificar = modo == "cond" && traza_habilitada;
        ResultadoVerificacion resultado{true, 0};
        if (verificar) {
            auto& monitor = static_cast<MonitorRW&>(*control);
            const auto traza = monitor.obtener_traza();
            resultado = verificar_traza(traza, politica);
            correcto = correcto && resultado.politica_ok;

            // Exportacion opcional de la traza, fuera de la medicion.
            if (const char* ruta = std::getenv("RW_TRAZA_ARCHIVO")) {
                std::ofstream archivo(ruta);
                if (!archivo) {
                    throw std::runtime_error("No se pudo abrir el archivo de traza.");
                }

                archivo << "anotacion\thebra\ttipo\taccion\tturno\n";
                for (std::size_t i = 0; i < traza.size(); ++i) {
                    const auto& a = traza[i];
                    const char* tipo = a.tipo == Tipo::Lectora ? "Lectora" : "Escritora";
                    const char* accion = a.accion == Accion::Pide ? "Pide" :
                                         a.accion == Accion::Entra ? "Entra" : "Sale";

                    archivo << i << '\t' << a.hebra << '\t' << tipo << '\t'
                            << accion << '\t' << a.turno << '\n';
                }

                archivo.close();
                if (!archivo) {
                    throw std::runtime_error("No se pudo escribir la traza completa.");
                }
            }
        }

        EstadisticasEspera espera_lectoras;
        EstadisticasEspera espera_escritoras;
        for (int i = 0; i < L + E; ++i) {
            auto& grupo = i < L ? espera_lectoras : espera_escritoras;
            grupo.total_us += esperas[i].total_us;
            if (esperas[i].maximo_us > grupo.maximo_us) {
                grupo.maximo_us = esperas[i].maximo_us;
            }
        }
        double pared_ms = std::chrono::duration<double, std::milli>(fin - inicio).count();
        double cpu_ms = (cpu_fin.tv_sec - cpu_inicio.tv_sec) * 1000.0 +
                        (cpu_fin.tv_nsec - cpu_inicio.tv_nsec) / 1000000.0;

        std::cout << "modo=" << modo << '\n'
                  << "politica=" << nombre_politica << '\n'
                  << "operaciones_lectura=" << L * K << '\n'
                  << "operaciones_escritura=" << E * K << '\n'
                  << "operaciones_totales=" << (L + E) * K << '\n'
                  << "Hebras finalizadas: " << hebras.size() << '\n'
                  << "version_final=" << registro.version << '\n'
                  << "doble_version_final=" << registro.doble_version << '\n'
                  << "inconsistencias=" << diagnostico.inconsistencias.load() << '\n'
                  << "violaciones_exclusion=" << diagnostico.violaciones_exclusion.load() << '\n'
                  << "max_lectoras_simultaneas=" << diagnostico.max_lectoras.load() << '\n'
                  << "correcto=" << (correcto ? "SI" : "NO") << '\n';
        if (verificar) {
            std::cout << "politica_ok=" << (resultado.politica_ok ? "SI" : "NO") << '\n'
                      << "evidencia=" << resultado.evidencia << '\n';
        }
        std::cout << std::fixed << std::setprecision(3)
                  << "tiempo_pared_ms=" << pared_ms << '\n'
                  << "tiempo_cpu_ms=" << cpu_ms << '\n'
                  << "espera_lectoras_prom_us=" << espera_lectoras.total_us / (L * K) << '\n'
                  << "espera_lectoras_max_us=" << espera_lectoras.maximo_us << '\n'
                  << "espera_escritoras_prom_us=" << espera_escritoras.total_us / (E * K) << '\n'
                  << "espera_escritoras_max_us=" << espera_escritoras.maximo_us << '\n';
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
