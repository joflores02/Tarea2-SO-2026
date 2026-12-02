#include "verificador.h"

#include <cstddef>
#include <iostream>
#include <unordered_map>

ResultadoVerificacion verificar_traza(
    const std::vector<AnotacionTraza>& traza, Politica politica) {
    // Estado reconstruido: independiente del estado real del monitor.
    long lectoras_activas = 0;
    long escritoras_activas = 0;
    long lectoras_pendientes = 0;
    long escritoras_pendientes = 0;
    long evidencia = 0;
    long siguiente_turno_pedido = 0;
    long siguiente_turno_entrada = 0;

    // Cada hebra puede tener como maximo una solicitud en curso.
    struct Solicitud {
        Tipo tipo;
        long turno;
        bool activa;
    };
    std::unordered_map<int, Solicitud> solicitudes;

    // Indice desde cero, igual que en el vector de anotaciones.
    auto error = [&](std::size_t i, const char* regla) -> ResultadoVerificacion {
        std::cerr << "Violacion de traza en anotacion " << i
                  << ": " << regla << '\n';
        return {false, evidencia};
    };

    if (politica != Politica::Lectores && politica != Politica::Escritores &&
        politica != Politica::Fifo)
        return error(0, "politica desconocida");

    // En esta tarea L, E y K son positivos: una traza completa no es vacia.
    // No llamar al verificador si se ejecuto con notraza.
    if (traza.empty())
        return error(0, "traza vacia");

    for (std::size_t i = 0; i < traza.size(); ++i) {
        const auto& a = traza[i];
        if (a.tipo != Tipo::Lectora && a.tipo != Tipo::Escritora)
            return error(i, "tipo de hebra desconocido");
        const bool lectora = (a.tipo == Tipo::Lectora);

        if (politica != Politica::Fifo && a.turno != -1)
            return error(i, "turno debe ser -1 fuera de FIFO");

        switch (a.accion) {
        case Accion::Pide: {
            if (solicitudes.find(a.hebra) != solicitudes.end())
                return error(i, "la hebra ya tiene una solicitud en curso");

            if (politica == Politica::Fifo) {
                if (a.turno != siguiente_turno_pedido)
                    return error(i, "FIFO: turnos de registro no consecutivos");
                ++siguiente_turno_pedido;
            }

            if (lectora) {
                // R3: Pide debe ir seguido inmediatamente de su Entra
                // si no hay escritora activa al registrar la solicitud.
                if (politica == Politica::Lectores && escritoras_activas == 0) {
                    if (i + 1 == traza.size())
                        return error(i, "lectores: falta Entra inmediato");
                    const auto& siguiente = traza[i + 1];
                    if (siguiente.hebra != a.hebra ||
                        siguiente.tipo != a.tipo ||
                        siguiente.accion != Accion::Entra ||
                        siguiente.turno != a.turno)
                        return error(i + 1, "lectores: se esperaba Entra inmediato");
                }
                if (politica == Politica::Escritores && escritoras_pendientes > 0)
                    ++evidencia;
                ++lectoras_pendientes;
            } else {
                ++escritoras_pendientes;
            }
            solicitudes.emplace(a.hebra, Solicitud{a.tipo, a.turno, false});
            break;
        }
        case Accion::Entra: {
            auto it = solicitudes.find(a.hebra);
            if (it == solicitudes.end() || it->second.activa ||
                it->second.tipo != a.tipo || it->second.turno != a.turno)
                return error(i, "Entra sin Pide pendiente correspondiente");

            if (escritoras_activas > 0 || (!lectora && lectoras_activas > 0))
                return error(i, "exclusion mutua incumplida");

            if (politica == Politica::Lectores && !lectora && lectoras_pendientes > 0)
                return error(i, "lectores: escritora entra con lectoras pendientes");

            if (politica == Politica::Escritores && lectora && escritoras_pendientes > 0)
                return error(i, "escritores: lectora entra con escritoras pendientes");

            if (politica == Politica::Fifo) {
                if (a.turno != siguiente_turno_entrada)
                    return error(i, "FIFO: admision fuera de orden");
                ++siguiente_turno_entrada;
            }

            // Contar evidencia antes de incorporar la nueva lectora.
            if (lectora) {
                if (politica == Politica::Lectores && escritoras_pendientes > 0)
                    ++evidencia;
                if (politica == Politica::Fifo && lectoras_activas > 0)
                    ++evidencia;
                --lectoras_pendientes;
                ++lectoras_activas;
            } else {
                --escritoras_pendientes;
                ++escritoras_activas;
            }
            it->second.activa = true;
            break;
        }
        case Accion::Sale: {
            auto it = solicitudes.find(a.hebra);
            if (it == solicitudes.end() || !it->second.activa ||
                it->second.tipo != a.tipo || it->second.turno != a.turno)
                return error(i, "Sale sin Entra activo correspondiente");
            if (lectora)
                --lectoras_activas;
            else
                --escritoras_activas;
            solicitudes.erase(it);
            break;
        }
        default:
            return error(i, "accion desconocida");
        }
    }

    // Al verificar despues de join(), no debe quedar ninguna solicitud en curso.
    if (!solicitudes.empty() || lectoras_activas != 0 || escritoras_activas != 0 ||
        lectoras_pendientes != 0 || escritoras_pendientes != 0) {
        std::cerr << "Violacion de traza al finalizar (indice " << traza.size()
                  << "): quedan solicitudes activas o pendientes\n";
        return {false, evidencia};
    }

    return {true, evidencia};
}
