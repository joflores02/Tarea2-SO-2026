#include "monitor_rw.h"
#include <stdexcept>

MonitorRW::MonitorRW(Politica p) : politica(p) {
    if (p != Politica::Lectores && p != Politica::Escritores && p != Politica::Fifo)
        throw std::invalid_argument("Politica no implementada.");
}

void MonitorRW::configurar_traza(bool habilitada) {
    std::unique_lock<std::mutex> lock(m);
    traza_habilitada = habilitada;
}

std::vector<AnotacionTraza> MonitorRW::obtener_traza() {
    std::unique_lock<std::mutex> lock(m);
    return traza;
}

void MonitorRW::anotar(Tipo tipo, Accion accion, long turno) {
    if (traza_habilitada)
        traza.push_back({id_hebra, tipo, accion, turno});
}

long MonitorRW::turno_salida() {
    if (politica != Politica::Fifo || !traza_habilitada)
        return -1;
    long turno = turnos_activos.at(id_hebra);
    turnos_activos.erase(id_hebra);
    return turno;
}

void MonitorRW::entrar_lectura() {
    std::unique_lock<std::mutex> lock(m);
    if (politica == Politica::Fifo) {
        const long turno = siguiente_turno++;
        ++lectoras_esperando;
        anotar(Tipo::Lectora, Accion::Pide, turno);
        cv_fifo.wait(lock, [this, turno] {
            return turno == turno_admitir && !escritora_activa;
        });
        --lectoras_esperando;
        ++lectoras_activas;
        ++turno_admitir;
        if (traza_habilitada)
            turnos_activos[id_hebra] = turno;
        anotar(Tipo::Lectora, Accion::Entra, turno);
        cv_fifo.notify_all();
        return;
    }
    ++lectoras_esperando;
    anotar(Tipo::Lectora, Accion::Pide);
    cv_lectoras.wait(lock, [this] {
        return !escritora_activa &&
               (politica == Politica::Lectores || escritoras_esperando == 0);
    });
    --lectoras_esperando;
    ++lectoras_activas;
    anotar(Tipo::Lectora, Accion::Entra);
}

void MonitorRW::salir_lectura() {
    std::unique_lock<std::mutex> lock(m);
    --lectoras_activas;
    anotar(Tipo::Lectora, Accion::Sale, turno_salida());
    if (politica == Politica::Fifo) {
        if (lectoras_activas == 0)
            cv_fifo.notify_all();
        return;
    }
    if (lectoras_activas == 0)
        cv_escritoras.notify_all();
}

void MonitorRW::entrar_escritura() {
    std::unique_lock<std::mutex> lock(m);
    if (politica == Politica::Fifo) {
        const long turno = siguiente_turno++;
        ++escritoras_esperando;
        anotar(Tipo::Escritora, Accion::Pide, turno);
        cv_fifo.wait(lock, [this, turno] {
            return turno == turno_admitir && !escritora_activa &&
                   lectoras_activas == 0;
        });
        --escritoras_esperando;
        escritora_activa = true;
        ++turno_admitir;
        if (traza_habilitada)
            turnos_activos[id_hebra] = turno;
        anotar(Tipo::Escritora, Accion::Entra, turno);
        return;
    }
    ++escritoras_esperando;
    anotar(Tipo::Escritora, Accion::Pide);
    cv_escritoras.wait(lock, [this] {
        return !escritora_activa && lectoras_activas == 0 &&
               (politica == Politica::Escritores || lectoras_esperando == 0);
    });
    --escritoras_esperando;
    escritora_activa = true;
    anotar(Tipo::Escritora, Accion::Entra);
}

void MonitorRW::salir_escritura() {
    std::unique_lock<std::mutex> lock(m);
    escritora_activa = false;
    anotar(Tipo::Escritora, Accion::Sale, turno_salida());
    if (politica == Politica::Fifo) {
        cv_fifo.notify_all();
        return;
    }
    if (politica == Politica::Lectores) {
        if (lectoras_esperando > 0)
            cv_lectoras.notify_all();
        else
            cv_escritoras.notify_all();
    } else {
        if (escritoras_esperando > 0)
            cv_escritoras.notify_all();
        else
            cv_lectoras.notify_all();
    }
}
