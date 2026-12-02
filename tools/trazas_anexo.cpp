// trazas_anexo.cpp — extrae un fragmento REAL de traza para el anexo.
// Uso: ./trazas_anexo <lectores|escritores|fifo> L E K dl de
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include "monitor_rw.h"
#include "verificador.h"

int main(int argc, char** argv) {
    if (argc != 7) return 1;
    std::string ps = argv[1];
    Politica p = ps == "lectores" ? Politica::Lectores : ps == "escritores" ? Politica::Escritores : Politica::Fifo;
    int L = atoi(argv[2]), E = atoi(argv[3]), K = atoi(argv[4]), dl = atoi(argv[5]), de = atoi(argv[6]);
    MonitorRW mon(p, true);
    std::vector<std::thread> hs;
    for (int i = 0; i < L; i++) hs.emplace_back([&, i] { id_hebra = i;
        for (int k = 0; k < K; k++) { mon.entrar_lectura(); if (dl) std::this_thread::sleep_for(std::chrono::microseconds(dl)); mon.salir_lectura(); } });
    for (int j = 0; j < E; j++) hs.emplace_back([&, j] { id_hebra = L + j;
        for (int k = 0; k < K; k++) { mon.entrar_escritura(); if (de) std::this_thread::sleep_for(std::chrono::microseconds(de)); mon.salir_escritura(); } });
    for (auto& h : hs) h.join();
    auto tr = mon.obtener_traza();
    auto r = verificar_traza(tr, p);
    // Reproduce el estado y busca el primer evento que cuenta como evidencia.
    int la = 0, ea = 0, lp = 0, ep = 0; long ev = -1;
    struct Est { int la, ea, lp, ep; };
    std::vector<Est> est(tr.size());
    for (size_t i = 0; i < tr.size(); i++) {
        auto& a = tr[i]; bool lect = a.tipo == Tipo::Lectora;
        if (a.accion == Accion::Pide) {
            if (lect && p == Politica::Escritores && ep > 0 && ev < 0 && i > 20) ev = i;
            (lect ? lp : ep)++;
        } else if (a.accion == Accion::Entra) {
            if (lect && ev < 0 && i > 20 && ((p == Politica::Lectores && ep > 0) || (p == Politica::Fifo && la > 0))) ev = i;
            if (lect) { lp--; la++; } else { ep--; ea++; }
        } else { if (lect) la--; else ea--; }
        est[i] = {la, ea, lp, ep};
    }
    std::printf("politica=%s politica_ok=%s evidencia=%ld (evento marcado: %ld)\n", argv[1], r.ok ? "SI" : "NO", r.evidencia, ev);
    long ini = ev - 5 < 0 ? 0 : ev - 5, fin = ev + 9 < (long)tr.size() ? ev + 9 : (long)tr.size();
    const char* acc[] = {"Pide ", "Entra", "Sale "};
    for (long i = ini; i < fin; i++) {
        auto& a = tr[i]; bool lect = a.tipo == Tipo::Lectora;
        char id[16]; std::snprintf(id, sizeof id, "%c%d", lect ? 'L' : 'E', lect ? a.hebra : a.hebra - L);
        char t[16] = ""; if (p == Politica::Fifo) std::snprintf(t, sizeof t, "t=%ld", a.turno);
        std::printf("[%5ld] %-3s %s %-6s | lec_act=%d esc_act=%d lec_pend=%d esc_pend=%d%s\n", i, id, acc[(int)a.accion], t,
                    est[i].la, est[i].ea, est[i].lp, est[i].ep, i == ev ? "   <-- evidencia" : "");
    }
}