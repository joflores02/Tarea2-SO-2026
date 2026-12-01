#ifndef CONTROL_ATOMICO_RW_H
#define CONTROL_ATOMICO_RW_H

#include "control_rw.h"

#include <atomic>
#include <cstdint>

struct IntentosFallidos {
    std::uint64_t recurso_ocupado = 0;
    std::uint64_t escritoras_esperando = 0;
    std::uint64_t cas_fallido = 0;
};

class ControlAtomicoRW : public ControlRW {
public:
    ControlAtomicoRW();
    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;
    static IntentosFallidos obtener_intentos();

private:
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

    // Bits 0-9: lectoras. Bit 10: escritora activa. Bits 11-20: escritoras esperando.
    // Bits 21-63 sin uso. Cada contador admite 1023. L + E <= 1000 evita desbordamientos.
    static constexpr std::uint64_t mascara_lectoras = (std::uint64_t{1} << 10) - 1;
    static constexpr std::uint64_t escritora_activa = std::uint64_t{1} << 10;
    static constexpr std::uint64_t una_escritora_esperando = std::uint64_t{1} << 11;
    static constexpr std::uint64_t mascara_escritoras_esperando =
        mascara_lectoras << 11;

    std::atomic<std::uint64_t> estado{0};
    // Cada hebra mantiene sus contadores separados del estado de admision.
    static thread_local IntentosFallidos intentos;
};

#endif
