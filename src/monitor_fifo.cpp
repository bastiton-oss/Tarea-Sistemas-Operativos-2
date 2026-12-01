#include "monitor_rw.h"

void MonitorRW::entrar_lectura_fifo(std::unique_lock<std::mutex>& lk, long turno) {
    cv_fifo.wait(lk, [&] {
        return turno == turno_admision && !escritora_activa;
    });
    lectoras_activas++;
    turno_admision++;
    // La siguiente lectora puede entrar sin esperar a que esta termine.
    cv_fifo.notify_all();
}

void MonitorRW::salir_lectura_fifo(std::unique_lock<std::mutex>&) {
    lectoras_activas--;
    if (lectoras_activas == 0) cv_fifo.notify_all();
}

void MonitorRW::entrar_escritura_fifo(std::unique_lock<std::mutex>& lk, long turno) {
    cv_fifo.wait(lk, [&] {
        return turno == turno_admision && !escritora_activa && lectoras_activas == 0;
    });
    escritora_activa = true;
    turno_admision++;
}

void MonitorRW::salir_escritura_fifo(std::unique_lock<std::mutex>&) {
    escritora_activa = false;
    cv_fifo.notify_all();
}
