#ifndef CONTROL_ATOMICO_RW_H
#define CONTROL_ATOMICO_RW_H

#include "control_rw.h"

class ControlAtomicoRW : public ControlRW {
public:
    ControlAtomicoRW();
    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;

private:
    // El bloque 2 definira la palabra atomica y su comprobacion de R9.
};

#endif
