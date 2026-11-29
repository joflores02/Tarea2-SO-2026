#ifndef MONITOR_RW_H
#define MONITOR_RW_H

#include "control_rw.h"

#include <mutex>
#include <condition_variable>
#include <vector>

class MonitorRW : public ControlRW {
public:
    explicit MonitorRW(Politica p);
    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;
    std::vector<AnotacionTraza> obtener_traza();

    // Propuesta para notraza: configurar antes de crear las hebras.
    void configurar_traza(bool habilitada);

private:
    Politica politica;
    std::mutex m;
    std::vector<AnotacionTraza> traza;
    std::condition_variable cv_lectoras;
    std::condition_variable cv_escritoras;
    int lectoras_activas = 0;
    int lectoras_esperando = 0;
    int escritoras_esperando = 0;
    bool escritora_activa = false;
    bool traza_habilitada = true;

    // Se llama exclusivamente con el mutex adquirido.
    void anotar(Tipo tipo, Accion accion);
};

#endif
