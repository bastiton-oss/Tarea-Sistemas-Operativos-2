#pragma once
#include <atomic>

struct Registro {
    long version = 0;
    long doble_version = 0;
};

struct DiagnosticoR2 {
    std::atomic<int> lectoras_activas{0};
    std::atomic<int> escritoras_activas{0};
    std::atomic<int> max_lectoras{0};
    std::atomic<long> violaciones_exclusion{0};
    std::atomic<long> inconsistencias{0};

    void entrar_lectura() {
        int activas = lectoras_activas.fetch_add(1) + 1;
        int maximo = max_lectoras.load();
        while (activas > maximo && !max_lectoras.compare_exchange_weak(maximo, activas)) {}
        if (escritoras_activas.load() > 0) {
            violaciones_exclusion.fetch_add(1);
        }
    }

    void salir_lectura() {
        if (escritoras_activas.load() > 0) {
            violaciones_exclusion.fetch_add(1);
        }
        lectoras_activas.fetch_sub(1);
    }

    void entrar_escritura() {
        int activas = escritoras_activas.fetch_add(1) + 1;
        if (activas > 1 || lectoras_activas.load() > 0) {
            violaciones_exclusion.fetch_add(1);
        }
    }

    void salir_escritura() {
        if (escritoras_activas.load() > 1 || lectoras_activas.load() > 0) {
            violaciones_exclusion.fetch_add(1);
        }
        escritoras_activas.fetch_sub(1);
    }

    void verificar_lectura(const Registro& reg) {
        long version = reg.version;
        long doble_version = reg.doble_version;
        if (doble_version != 2 * version) {
            inconsistencias.fetch_add(1);
        }
    }

    bool verificar_final(const Registro& reg, long escrituras_esperadas) const {
        return reg.version == escrituras_esperadas &&
               reg.doble_version == 2 * escrituras_esperadas &&
               inconsistencias.load() == 0 && violaciones_exclusion.load() == 0 &&
               lectoras_activas.load() == 0 && escritoras_activas.load() == 0;
    }
};
