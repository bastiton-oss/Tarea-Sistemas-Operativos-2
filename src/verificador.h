#pragma once
#include <string>
#include "control_rw.h"

struct ResultadoTraza {
    bool ok = true;
    long evidencia = 0;
    std::string detalle;
};

ResultadoTraza verificar_traza(const std::vector<AnotacionTraza>& traza, Politica politica);
