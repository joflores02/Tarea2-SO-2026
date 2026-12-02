#ifndef VERIFICADOR_H
#define VERIFICADOR_H

#include "control_rw.h"

#include <vector>

struct ResultadoVerificacion {
    bool politica_ok;
    long evidencia;
};

ResultadoVerificacion verificar_traza(
    const std::vector<AnotacionTraza>& traza, Politica politica);

#endif
