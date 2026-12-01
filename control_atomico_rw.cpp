#include "control_atomico_rw.h"

#include <thread>

thread_local IntentosFallidos ControlAtomicoRW::intentos;

// El protocolo no garantiza progreso lock-free.
// Una escritora suspendida puede impedir que las demas completen operaciones.
ControlAtomicoRW::ControlAtomicoRW() = default;

IntentosFallidos ControlAtomicoRW::obtener_intentos() {
    return intentos;
}

void ControlAtomicoRW::entrar_lectura() {
    for (;;) {
        auto actual = estado.load();
        if ((actual & escritora_activa) != 0) {
            ++intentos.recurso_ocupado;
        } else if ((actual & mascara_escritoras_esperando) != 0) {
            ++intentos.escritoras_esperando;
        } else if (estado.compare_exchange_weak(actual, actual + 1)) {
            return;
        } else {
            ++intentos.cas_fallido;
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
        if ((actual & (mascara_lectoras | escritora_activa)) != 0) {
            ++intentos.recurso_ocupado;
        } else {
            // El mismo CAS descuenta la espera y activa la escritora.
            auto nuevo = (actual - una_escritora_esperando) | escritora_activa;
            if (estado.compare_exchange_weak(actual, nuevo)) {
                return;
            }
            ++intentos.cas_fallido;
        }
        std::this_thread::yield();
    }
}

void ControlAtomicoRW::salir_escritura() {
    estado.fetch_and(~escritora_activa);
}
