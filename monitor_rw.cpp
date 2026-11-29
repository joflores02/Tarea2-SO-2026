#include "monitor_rw.h"
#include <stdexcept>

MonitorRW::MonitorRW(Politica p) : politica(p) {
    if (p != Politica::Lectores)
        throw std::invalid_argument("Politica aun no implementada.");
}

void MonitorRW::configurar_traza(bool habilitada) {
    std::unique_lock<std::mutex> lock(m);
    traza_habilitada = habilitada;
}

std::vector<AnotacionTraza> MonitorRW::obtener_traza() {
    std::unique_lock<std::mutex> lock(m);
    return traza;
}

void MonitorRW::anotar(Tipo tipo, Accion accion) {
    if (traza_habilitada)
        traza.push_back({id_hebra, tipo, accion, -1});
}

void MonitorRW::entrar_lectura() {
    std::unique_lock<std::mutex> lock(m);
    ++lectoras_esperando;
    anotar(Tipo::Lectora, Accion::Pide);
    cv_lectoras.wait(lock, [this] { return !escritora_activa; });
    --lectoras_esperando;
    ++lectoras_activas;
    anotar(Tipo::Lectora, Accion::Entra);
}

void MonitorRW::salir_lectura() {
    std::unique_lock<std::mutex> lock(m);
    --lectoras_activas;
    anotar(Tipo::Lectora, Accion::Sale);
    if (lectoras_activas == 0)
        cv_escritoras.notify_all();
}

void MonitorRW::entrar_escritura() {
    std::unique_lock<std::mutex> lock(m);
    ++escritoras_esperando;
    anotar(Tipo::Escritora, Accion::Pide);
    cv_escritoras.wait(lock, [this] {
        return !escritora_activa && lectoras_activas == 0 &&
               lectoras_esperando == 0;
    });
    --escritoras_esperando;
    escritora_activa = true;
    anotar(Tipo::Escritora, Accion::Entra);
}

void MonitorRW::salir_escritura() {
    std::unique_lock<std::mutex> lock(m);
    escritora_activa = false;
    anotar(Tipo::Escritora, Accion::Sale);
    if (lectoras_esperando > 0)
        cv_lectoras.notify_all();
    else
        cv_escritoras.notify_all();
}
