#include "monitor_rw.h"
#include <stdexcept>

thread_local int id_hebra = -1;

MonitorRW::MonitorRW(Politica p, bool registrar)
    : politica(p), registrar_traza(registrar) {}

void MonitorRW::anotar(Tipo t, Accion a, long turno) {
    if (!registrar_traza) return;
    traza.push_back({id_hebra, t, a, turno});
}

void MonitorRW::entrar_lectura() {
    std::unique_lock<std::mutex> lk(m);
    long turno = politica == Politica::Fifo ? siguiente_turno++ : -1;
    anotar(Tipo::Lectora, Accion::Pide, turno);
    switch (politica) {
        case Politica::Lectores:   entrar_lectura_lectores(lk); break;
        case Politica::Escritores: entrar_lectura_escritores(lk); break;
        case Politica::Fifo:       entrar_lectura_fifo(lk, turno); break;
        default: throw std::logic_error("politica no implementada aun");
    }
    if (politica == Politica::Fifo && registrar_traza) turnos_activos[id_hebra] = turno;
    anotar(Tipo::Lectora, Accion::Entra, turno);
}

void MonitorRW::salir_lectura() {
    std::unique_lock<std::mutex> lk(m);
    long turno = politica == Politica::Fifo && registrar_traza ? turnos_activos.at(id_hebra) : -1;
    anotar(Tipo::Lectora, Accion::Sale, turno);
    if (politica == Politica::Fifo && registrar_traza) turnos_activos.erase(id_hebra);
    switch (politica) {
        case Politica::Lectores:   salir_lectura_lectores(lk); break;
        case Politica::Escritores: salir_lectura_escritores(lk); break;
        case Politica::Fifo:       salir_lectura_fifo(lk); break;
        default: throw std::logic_error("politica no implementada aun");
    }
}

void MonitorRW::entrar_escritura() {
    std::unique_lock<std::mutex> lk(m);
    long turno = politica == Politica::Fifo ? siguiente_turno++ : -1;
    anotar(Tipo::Escritora, Accion::Pide, turno);
    switch (politica) {
        case Politica::Lectores:   entrar_escritura_lectores(lk); break;
        case Politica::Escritores: entrar_escritura_escritores(lk); break;
        case Politica::Fifo:       entrar_escritura_fifo(lk, turno); break;
        default: throw std::logic_error("politica no implementada aun");
    }
    if (politica == Politica::Fifo && registrar_traza) turnos_activos[id_hebra] = turno;
    anotar(Tipo::Escritora, Accion::Entra, turno);
}

void MonitorRW::salir_escritura() {
    std::unique_lock<std::mutex> lk(m);
    long turno = politica == Politica::Fifo && registrar_traza ? turnos_activos.at(id_hebra) : -1;
    anotar(Tipo::Escritora, Accion::Sale, turno);
    if (politica == Politica::Fifo && registrar_traza) turnos_activos.erase(id_hebra);
    switch (politica) {
        case Politica::Lectores:   salir_escritura_lectores(lk); break;
        case Politica::Escritores: salir_escritura_escritores(lk); break;
        case Politica::Fifo:       salir_escritura_fifo(lk); break;
        default: throw std::logic_error("politica no implementada aun");
    }
}

std::vector<AnotacionTraza> MonitorRW::obtener_traza() {
    std::lock_guard<std::mutex> lk(m);
    return traza;
}

// --- R3: Prioridad de lectores ---
void MonitorRW::entrar_lectura_lectores(std::unique_lock<std::mutex>& lk) {
    while (escritora_activa) {
        lectoras_esperando++;
        cv_lectoras.wait(lk);
        lectoras_esperando--;
    }
    lectoras_activas++;
}

void MonitorRW::salir_lectura_lectores(std::unique_lock<std::mutex>&) {
    lectoras_activas--;
    if (lectoras_activas == 0 && lectoras_esperando == 0 && escritoras_esperando > 0) {
        cv_escritoras.notify_one();
    }
}

void MonitorRW::entrar_escritura_lectores(std::unique_lock<std::mutex>& lk) {
    escritoras_esperando++;
    while (escritora_activa || lectoras_activas > 0 || lectoras_esperando > 0) {
        cv_escritoras.wait(lk);
    }
    escritoras_esperando--;
    escritora_activa = true;
}

void MonitorRW::salir_escritura_lectores(std::unique_lock<std::mutex>&) {
    escritora_activa = false;
    if (lectoras_esperando > 0) {
        cv_lectoras.notify_all();
    } else if (escritoras_esperando > 0) {
        cv_escritoras.notify_one();
    }
}

// --- R4: Prioridad de escritores ---
void MonitorRW::entrar_lectura_escritores(std::unique_lock<std::mutex>& lk) {
    while (escritora_activa || escritoras_esperando > 0) {
        cv_lectoras.wait(lk);
    }
    lectoras_activas++;
}

void MonitorRW::salir_lectura_escritores(std::unique_lock<std::mutex>&) {
    lectoras_activas--;
    if (lectoras_activas == 0 && escritoras_esperando > 0) {
        cv_escritoras.notify_one();
    }
}

void MonitorRW::entrar_escritura_escritores(std::unique_lock<std::mutex>& lk) {
    escritoras_esperando++;
    while (escritora_activa || lectoras_activas > 0) {
        cv_escritoras.wait(lk);
    }
    escritoras_esperando--;
    escritora_activa = true;
}

void MonitorRW::salir_escritura_escritores(std::unique_lock<std::mutex>&) {
    escritora_activa = false;
    if (escritoras_esperando > 0) {
        cv_escritoras.notify_one();
    } else {
        cv_lectoras.notify_all();
    }
}
