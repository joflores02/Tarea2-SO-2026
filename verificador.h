#ifndef VERIFICADOR_H
#define VERIFICADOR_H

#include "control_rw.h"

#include <vector>

// Propuesta de retorno: los dos datos que necesita el resumen de ejecucion.
struct ResultadoVerificacion {
    bool politica_ok;
    long evidencia;
};

ResultadoVerificacion verificar_traza(
    const std::vector<AnotacionTraza>& traza, Politica politica);

#endif
