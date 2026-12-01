#include <atomic>
#include <chrono>
#include <ctime>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "control_atomico_rw.h"
#include "control_rw.h"
#include "monitor_rw.h"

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
};

struct MetricasEspera {
    double suma_us = 0.0;
    double max_us = 0.0;
};

static void actualizar_max(std::atomic<int>& maximo, int valor) {
    int actual = maximo.load();
    while (valor > actual && !maximo.compare_exchange_weak(actual, valor)) {}
}

static bool parsear_long(const std::string& s, long& out) {
    if (s.empty()) return false;
    try {
        std::size_t pos = 0;
        long val = std::stol(s, &pos, 10);
        if (pos != s.size()) return false;
        out = val;
        return true;
    } catch (...) {
        return false;
    }
}

static double obtener_cpu_ms() {
#ifdef CLOCK_PROCESS_CPUTIME_ID
    struct timespec ts{};
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts) == 0) {
        return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
    }
#endif
    return 0.0;
}

int main(int argc, char* argv[]) {
    if (argc < 8 || argc > 9) {
        std::cerr << "Uso: ./rw <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]\n";
        return 1;
    }

    std::string modo = argv[1];
    std::string pol_str = argv[2];
    long L = 0, E = 0, K = 0, dur_lec_us = 0, dur_esc_us = 0;

    if (!parsear_long(argv[3], L) || !parsear_long(argv[4], E) ||
        !parsear_long(argv[5], K) || !parsear_long(argv[6], dur_lec_us) ||
        !parsear_long(argv[7], dur_esc_us)) {
        std::cerr << "Error: parametros numericos invalidos.\n";
        return 1;
    }

    bool notraza = false;
    if (argc == 9) {
        if (std::string(argv[8]) != "notraza") {
            std::cerr << "Error: argumento opcional invalido (se esperaba 'notraza').\n";
            return 1;
        }
        notraza = true;
    }

    if (L < 1 || E < 1 || (L + E) > 1000 || K < 1 || dur_lec_us < 0 || dur_esc_us < 0) {
        std::cerr << "Error: parametros fuera de rango (L>=1, E>=1, L+E<=1000, K>=1, dur>=0).\n";
        return 1;
    }

    constexpr long MAX_LONG = std::numeric_limits<long>::max();
    if (E > MAX_LONG / 2 || K > MAX_LONG / (2 * E) || K > MAX_LONG / (L + E)) {
        std::cerr << "Error: 2*E*K o (L+E)*K desborda el tipo long.\n";
        return 1;
    }

    Politica politica;
    if (pol_str == "lectores") {
        politica = Politica::Lectores;
    } else if (pol_str == "escritores") {
        politica = Politica::Escritores;
    } else if (pol_str == "fifo") {
        politica = Politica::Fifo;
    } else {
        std::cerr << "Error: politica invalida (lectores | escritores | fifo).\n";
        return 1;
    }

    if (modo != "cond" && modo != "atomic") {
        std::cerr << "Error: modo invalido (cond | atomic).\n";
        return 1;
    }

    if (modo == "atomic" && politica != Politica::Escritores) {
        std::cerr << "Error: el modo 'atomic' solo soporta la politica 'escritores'.\n";
        return 1;
    }

    std::unique_ptr<ControlRW> control;
    MonitorRW* monitor_ptr = nullptr;

    if (modo == "cond") {
        auto mon = std::make_unique<MonitorRW>(politica);
        monitor_ptr = mon.get();
        control = std::move(mon);
    } else {
        control = std::make_unique<ControlAtomicoRW>();
    }

    Registro reg{};
    DiagnosticoR2 diag{};
    std::vector<MetricasEspera> esp_lec(L);
    std::vector<MetricasEspera> esp_esc(E);
    std::vector<FallosAdmision> fallos_lec(L);
    std::vector<FallosAdmision> fallos_esc(E);

    std::vector<std::thread> hebras;
    hebras.reserve(static_cast<std::size_t>(L + E));

    double cpu_ini = obtener_cpu_ms();
    auto pared_ini = std::chrono::steady_clock::now();
    bool error_creacion = false;

    try {
        for (long i = 0; i < L; ++i) {
            hebras.emplace_back([&, i]() {
                id_hebra = static_cast<int>(i);
                MetricasEspera local_esp{};

                for (long k = 0; k < K; ++k) {
                    auto t_pide = std::chrono::steady_clock::now();
                    control->entrar_lectura();
                    auto t_entra = std::chrono::steady_clock::now();

                    double us = std::chrono::duration<double, std::micro>(t_entra - t_pide).count();
                    local_esp.suma_us += us;
                    if (us > local_esp.max_us) local_esp.max_us = us;

                    int act = diag.lectoras_activas.fetch_add(1) + 1;
                    actualizar_max(diag.max_lectoras, act);
                    if (diag.escritoras_activas.load() > 0) {
                        diag.violaciones_exclusion.fetch_add(1);
                    }

                    long v = reg.version;
                    long dv = reg.doble_version;
                    if (dv != 2 * v) {
                        diag.inconsistencias.fetch_add(1);
                    }

                    if (dur_lec_us > 0) {
                        std::this_thread::sleep_for(std::chrono::microseconds(dur_lec_us));
                    }

                    if (diag.escritoras_activas.load() > 0) {
                        diag.violaciones_exclusion.fetch_add(1);
                    }
                    diag.lectoras_activas.fetch_sub(1);

                    control->salir_lectura();
                }

                esp_lec[i] = local_esp;
                if (modo == "atomic") {
                    fallos_lec[i] = ControlAtomicoRW::fallos_hebra_actual();
                }
            });
        }

        for (long j = 0; j < E; ++j) {
            hebras.emplace_back([&, j]() {
                id_hebra = static_cast<int>(L + j);
                MetricasEspera local_esp{};

                for (long k = 0; k < K; ++k) {
                    auto t_pide = std::chrono::steady_clock::now();
                    control->entrar_escritura();
                    auto t_entra = std::chrono::steady_clock::now();

                    double us = std::chrono::duration<double, std::micro>(t_entra - t_pide).count();
                    local_esp.suma_us += us;
                    if (us > local_esp.max_us) local_esp.max_us = us;

                    int esc = diag.escritoras_activas.fetch_add(1) + 1;
                    if (esc > 1 || diag.lectoras_activas.load() > 0) {
                        diag.violaciones_exclusion.fetch_add(1);
                    }

                    reg.version++;
                    reg.doble_version = 2 * reg.version;

                    if (dur_esc_us > 0) {
                        std::this_thread::sleep_for(std::chrono::microseconds(dur_esc_us));
                    }

                    if (diag.escritoras_activas.load() > 1 || diag.lectoras_activas.load() > 0) {
                        diag.violaciones_exclusion.fetch_add(1);
                    }
                    diag.escritoras_activas.fetch_sub(1);

                    control->salir_escritura();
                }

                esp_esc[j] = local_esp;
                if (modo == "atomic") {
                    fallos_esc[j] = ControlAtomicoRW::fallos_hebra_actual();
                }
            });
        }
    } catch (const std::system_error& e) {
        std::cerr << "Error al crear hebras (" << hebras.size() << " creadas): " << e.what() << "\n";
        error_creacion = true;
    }

    for (auto& h : hebras) {
        if (h.joinable()) h.join();
    }

    if (error_creacion) {
        return 1;
    }

    auto pared_fin = std::chrono::steady_clock::now();
    double cpu_fin = obtener_cpu_ms();

    double pared_ms = std::chrono::duration<double, std::milli>(pared_fin - pared_ini).count();
    double cpu_ms = cpu_fin - cpu_ini;

    double suma_esp_lec = 0.0, max_esp_lec = 0.0;
    for (const auto& m : esp_lec) {
        suma_esp_lec += m.suma_us;
        if (m.max_us > max_esp_lec) max_esp_lec = m.max_us;
    }
    double prom_esp_lec = suma_esp_lec / static_cast<double>(L * K);

    double suma_esp_esc = 0.0, max_esp_esc = 0.0;
    for (const auto& m : esp_esc) {
        suma_esp_esc += m.suma_us;
        if (m.max_us > max_esp_esc) max_esp_esc = m.max_us;
    }
    double prom_esp_esc = suma_esp_esc / static_cast<double>(E * K);

    long version_esperada = E * K;
    bool correcto = (reg.version == version_esperada) &&
                    (reg.doble_version == 2 * version_esperada) &&
                    (diag.inconsistencias.load() == 0) &&
                    (diag.violaciones_exclusion.load() == 0);

    std::cout << "modo=" << modo
              << " politica=" << pol_str
              << " ops=" << (L + E) * K
              << " version=" << reg.version
              << " doble_version=" << reg.doble_version
              << " inconsistencias=" << diag.inconsistencias.load()
              << " max_lectoras=" << diag.max_lectoras.load()
              << " tiempo_pared_ms=" << pared_ms
              << " tiempo_cpu_ms=" << cpu_ms
              << " espera_lec_prom_us=" << prom_esp_lec
              << " espera_lec_max_us=" << max_esp_lec
              << " espera_esc_prom_us=" << prom_esp_esc
              << " espera_esc_max_us=" << max_esp_esc
              << " correcto=" << (correcto ? "SI" : "NO");

    if (modo == "cond" && !notraza && monitor_ptr != nullptr) {
        // Aqui se conectara verificar_traza(monitor_ptr->obtener_traza(), politica) cuando este R6
        std::cout << " traza_eventos=" << monitor_ptr->obtener_traza().size();
    } else if (modo == "atomic") {
        FallosAdmision tot{};
        for (const auto& f : fallos_lec) {
            tot.recurso_ocupado += f.recurso_ocupado;
            tot.escritoras_esperando += f.escritoras_esperando;
            tot.cas_fallido += f.cas_fallido;
        }
        for (const auto& f : fallos_esc) {
            tot.recurso_ocupado += f.recurso_ocupado;
            tot.cas_fallido += f.cas_fallido;
        }
        std::cout << " fallos_recurso_ocupado=" << tot.recurso_ocupado
                  << " fallos_escritoras_esperando=" << tot.escritoras_esperando
                  << " fallos_cas=" << tot.cas_fallido;
    }
    std::cout << "\n";

    return correcto ? 0 : 1;
}