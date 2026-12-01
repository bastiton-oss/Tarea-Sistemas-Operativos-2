#pragma once
#include <condition_variable>
#include <mutex>
#include <unordered_map>
#include <vector>
#include "control_rw.h"

class MonitorRW : public ControlRW {
public:
    explicit MonitorRW(Politica p, bool registrar_traza = true);
    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;
    std::vector<AnotacionTraza> obtener_traza();

private:
    Politica politica;
    bool registrar_traza = true;
    std::mutex m;
    std::vector<AnotacionTraza> traza;

    int lectoras_activas = 0;
    int lectoras_esperando = 0;
    bool escritora_activa = false;
    int escritoras_esperando = 0;

    std::condition_variable cv_lectoras;
    std::condition_variable cv_escritoras;

    std::condition_variable cv_fifo;
    long siguiente_turno = 0;
    long turno_admision = 0;
    std::unordered_map<int, long> turnos_activos;

    void anotar(Tipo t, Accion a, long turno = -1);

    void entrar_lectura_lectores(std::unique_lock<std::mutex>& lk);
    void salir_lectura_lectores(std::unique_lock<std::mutex>& lk);
    void entrar_escritura_lectores(std::unique_lock<std::mutex>& lk);
    void salir_escritura_lectores(std::unique_lock<std::mutex>& lk);

    void entrar_lectura_escritores(std::unique_lock<std::mutex>& lk);
    void salir_lectura_escritores(std::unique_lock<std::mutex>& lk);
    void entrar_escritura_escritores(std::unique_lock<std::mutex>& lk);
    void salir_escritura_escritores(std::unique_lock<std::mutex>& lk);

    void entrar_lectura_fifo(std::unique_lock<std::mutex>& lk, long turno);
    void salir_lectura_fifo(std::unique_lock<std::mutex>& lk);
    void entrar_escritura_fifo(std::unique_lock<std::mutex>& lk, long turno);
    void salir_escritura_fifo(std::unique_lock<std::mutex>& lk);
};
