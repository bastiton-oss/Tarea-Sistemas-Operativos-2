#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "control_rw.h"
#include "monitor_rw.h"

struct ResultadoTrazaR7 {
    bool ok = true;
    long evidencia = 0;
    std::string detalle;
};

static ResultadoTrazaR7 auditar_traza_parte1(const std::vector<AnotacionTraza>& traza, Politica pol) {
    ResultadoTrazaR7 res{};
    int lec_act = 0, esc_act = 0;
    int lec_pend = 0, esc_pend = 0;

    for (std::size_t idx = 0; idx < traza.size(); ++idx) {
        const auto& ev = traza[idx];

        if (ev.accion == Accion::Pide) {
            if (ev.tipo == Tipo::Lectora) {
                if (pol == Politica::Escritores && esc_pend > 0) {
                    res.evidencia++;
                }
                if (pol == Politica::Lectores && esc_act == 0) {
                    if (idx + 1 >= traza.size() ||
                        traza[idx + 1].hebra != ev.hebra ||
                        traza[idx + 1].accion != Accion::Entra) {
                        res.ok = false;
                        res.detalle = "Violacion R3 en anotacion " + std::to_string(idx) +
                                      ": lectora pidio sin escritora activa y no entro inmediatamente";
                        return res;
                    }
                }
                lec_pend++;
            } else {
                esc_pend++;
            }
        } else if (ev.accion == Accion::Entra) {
            if (ev.tipo == Tipo::Lectora) {
                lec_pend--;
                if (esc_act > 0) {
                    res.ok = false;
                    res.detalle = "Violacion exclusion en " + std::to_string(idx) + ": lectora entro con escritora activa";
                    return res;
                }
                if (pol == Politica::Escritores && esc_pend > 0) {
                    res.ok = false;
                    res.detalle = "Violacion R4 en " + std::to_string(idx) + ": lectora entro con escritoras pendientes";
                    return res;
                }
                if (pol == Politica::Lectores && esc_pend > 0) {
                    res.evidencia++;
                }
                lec_act++;
            } else {
                esc_pend--;
                if (esc_act > 0 || lec_act > 0) {
                    res.ok = false;
                    res.detalle = "Violacion exclusion en " + std::to_string(idx) + ": escritora entro con recurso ocupado";
                    return res;
                }
                if (pol == Politica::Lectores && lec_pend > 0) {
                    res.ok = false;
                    res.detalle = "Violacion R3 en " + std::to_string(idx) + ": escritora entro con lectoras pendientes";
                    return res;
                }
                esc_act++;
            }
        } else {
            if (ev.tipo == Tipo::Lectora) {
                lec_act--;
            } else {
                esc_act--;
            }
        }
    }
    return res;
}

static bool correr_prueba(Politica pol, const std::string& nombre, int L, int E, long K, int dur_lec, int dur_esc) {
    MonitorRW monitor(pol, true);
    long version = 0;
    long doble_version = 0;
    std::atomic<int> lec_act{0}, esc_act{0};
    std::atomic<long> inconsistencias{0}, violaciones{0};

    std::vector<std::thread> hebras;
    for (int i = 0; i < L; ++i) {
        hebras.emplace_back([&, i]() {
            id_hebra = i;
            for (long k = 0; k < K; ++k) {
                monitor.entrar_lectura();
                lec_act.fetch_add(1);
                if (esc_act.load() > 0) violaciones.fetch_add(1);
                if (doble_version != 2 * version) inconsistencias.fetch_add(1);
                if (dur_lec > 0) std::this_thread::sleep_for(std::chrono::microseconds(dur_lec));
                if (esc_act.load() > 0) violaciones.fetch_add(1);
                lec_act.fetch_sub(1);
                monitor.salir_lectura();
            }
        });
    }

    for (int j = 0; j < E; ++j) {
        hebras.emplace_back([&, j]() {
            id_hebra = L + j;
            for (long k = 0; k < K; ++k) {
                monitor.entrar_escritura();
                int e = esc_act.fetch_add(1) + 1;
                if (e > 1 || lec_act.load() > 0) violaciones.fetch_add(1);
                version++;
                doble_version = 2 * version;
                if (dur_esc > 0) std::this_thread::sleep_for(std::chrono::microseconds(dur_esc));
                if (esc_act.load() > 1 || lec_act.load() > 0) violaciones.fetch_add(1);
                esc_act.fetch_sub(1);
                monitor.salir_escritura();
            }
        });
    }

    for (auto& h : hebras) h.join();

    auto traza = monitor.obtener_traza();
    auto aud = auditar_traza_parte1(traza, pol);
    bool inv_ok = (version == E * K) && (doble_version == 2 * E * K) &&
                  (inconsistencias.load() == 0) && (violaciones.load() == 0);

    std::cout << "[R7] politica=" << nombre
              << " L=" << L << " E=" << E << " K=" << K
              << " invariantes_ok=" << (inv_ok ? "SI" : "NO")
              << " politica_ok=" << (aud.ok ? "SI" : "NO")
              << " evidencia=" << aud.evidencia << "\n";
    if (!aud.ok) std::cout << "  Detalle: " << aud.detalle << "\n";

    return inv_ok && aud.ok;
}

int main() {
    bool ok = true;
    ok = correr_prueba(Politica::Lectores,   "lectores",   8, 1, 150, 500, 100) && ok;
    ok = correr_prueba(Politica::Lectores,   "lectores",   8, 8, 500,   0,   0) && ok;
    ok = correr_prueba(Politica::Escritores, "escritores", 2, 6, 100, 500, 200) && ok;
    ok = correr_prueba(Politica::Escritores, "escritores", 8, 8, 500,   0,   0) && ok;
    return ok ? 0 : 1;
}