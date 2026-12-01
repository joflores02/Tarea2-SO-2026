#include "control_atomico_rw.h"

#include <thread>

ControlAtomicoRW::ControlAtomicoRW() = default;

void ControlAtomicoRW::entrar_lectura() {
    for (;;) {
        auto actual = estado.load();
        if ((actual & (escritora_activa | mascara_escritoras_esperando)) == 0 &&
            estado.compare_exchange_weak(actual, actual + 1)) {
            return;
        }
        std::this_thread::yield();
    }
}

void ControlAtomicoRW::salir_lectura() {
    estado.fetch_sub(1);
}

void ControlAtomicoRW::entrar_escritura() {
    // Registrar la espera impide nuevas admisiones de lectoras.
    estado.fetch_add(una_escritora_esperando);

    for (;;) {
        auto actual = estado.load();
        if ((actual & (mascara_lectoras | escritora_activa)) == 0) {
            // El mismo CAS descuenta la espera y activa la escritora.
            auto nuevo = (actual - una_escritora_esperando) | escritora_activa;
            if (estado.compare_exchange_weak(actual, nuevo)) {
                return;
            }
        }
        std::this_thread::yield();
    }
}

void ControlAtomicoRW::salir_escritura() {
    estado.fetch_and(~escritora_activa);
}
