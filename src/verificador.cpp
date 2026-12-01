#include "verificador.h"
#include <unordered_map>

ResultadoTraza verificar_traza(const std::vector<AnotacionTraza>& traza, Politica politica) {
    struct Solicitud {
        Tipo tipo;
        long turno;
        bool activa = false;
    };

    ResultadoTraza res{};
    std::unordered_map<int, Solicitud> solicitudes;
    int lec_activas = 0, esc_activas = 0;
    int lec_pendientes = 0, esc_pendientes = 0;
    long siguiente_turno = 0, siguiente_ingreso = 0;

    auto fallar = [&](std::size_t indice, const std::string& regla) {
        res.ok = false;
        res.detalle = "Anotacion " + std::to_string(indice) + ": " + regla;
        return res;
    };

    if (politica != Politica::Lectores && politica != Politica::Escritores &&
        politica != Politica::Fifo) {
        return fallar(0, "politica invalida");
    }

    for (std::size_t i = 0; i < traza.size(); ++i) {
        const auto& ev = traza[i];
        if (ev.hebra < 0 || (ev.tipo != Tipo::Lectora && ev.tipo != Tipo::Escritora)) {
            return fallar(i, "hebra o tipo invalido");
        }
        if (politica != Politica::Fifo && ev.turno != -1) {
            return fallar(i, "el turno debe ser -1 fuera de FIFO");
        }

        auto solicitud = solicitudes.find(ev.hebra);
        if (ev.accion == Accion::Pide) {
            if (solicitud != solicitudes.end()) {
                return fallar(i, "la hebra ya tiene una solicitud pendiente o activa");
            }
            if (politica == Politica::Fifo && ev.turno != siguiente_turno++) {
                return fallar(i, "FIFO: los turnos de Pide deben ser consecutivos desde 0");
            }
            if (ev.tipo == Tipo::Lectora) {
                if (politica == Politica::Lectores && esc_activas == 0) {
                    if (i + 1 == traza.size() || traza[i + 1].hebra != ev.hebra ||
                        traza[i + 1].tipo != Tipo::Lectora ||
                        traza[i + 1].accion != Accion::Entra || traza[i + 1].turno != ev.turno) {
                        return fallar(i, "lectores: una lectora pidio sin escritora activa y no entro inmediatamente");
                    }
                }
                if (politica == Politica::Escritores && esc_pendientes > 0) res.evidencia++;
                lec_pendientes++;
            } else {
                esc_pendientes++;
            }
            solicitudes.emplace(ev.hebra, Solicitud{ev.tipo, ev.turno});
        } else if (ev.accion == Accion::Entra || ev.accion == Accion::Sale) {
            if (solicitud == solicitudes.end()) {
                return fallar(i, "Entra o Sale sin una solicitud previa");
            }
            auto& actual = solicitud->second;
            if (actual.tipo != ev.tipo || actual.turno != ev.turno) {
                return fallar(i, "el tipo o turno cambio dentro de la solicitud");
            }

            if (ev.accion == Accion::Entra) {
                if (actual.activa) return fallar(i, "la solicitud ya habia entrado");
                if (politica == Politica::Fifo && ev.turno != siguiente_ingreso++) {
                    return fallar(i, "FIFO: el ingreso no respeta el orden de los turnos");
                }
                if (ev.tipo == Tipo::Lectora) {
                    if (esc_activas > 0) return fallar(i, "exclusion: lectora entra con escritora activa");
                    if (politica == Politica::Escritores && esc_pendientes > 0) {
                        return fallar(i, "escritores: lectora entra con escritoras pendientes");
                    }
                    if ((politica == Politica::Lectores && esc_pendientes > 0) ||
                        (politica == Politica::Fifo && lec_activas > 0)) {
                        res.evidencia++;
                    }
                    lec_pendientes--;
                    lec_activas++;
                } else {
                    if (lec_activas > 0 || esc_activas > 0) {
                        return fallar(i, "exclusion: escritora entra con recurso ocupado");
                    }
                    if (politica == Politica::Lectores && lec_pendientes > 0) {
                        return fallar(i, "lectores: escritora entra con lectoras pendientes");
                    }
                    esc_pendientes--;
                    esc_activas++;
                }
                actual.activa = true;
            } else {
                if (!actual.activa) return fallar(i, "Sale sin haber entrado");
                if (ev.tipo == Tipo::Lectora) lec_activas--;
                else esc_activas--;
                solicitudes.erase(solicitud);
            }
        } else {
            return fallar(i, "accion invalida");
        }
    }

    if (!solicitudes.empty()) {
        return fallar(traza.size(), "fin de traza con solicitudes pendientes o activas");
    }
    return res;
}
