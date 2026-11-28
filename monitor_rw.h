#ifndef MONITOR_RW_H
#define MONITOR_RW_H

#include "control_rw.h"

#include <mutex>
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
    // El bloque 1 agregara el estado privado de admision y de traza.
};

#endif
