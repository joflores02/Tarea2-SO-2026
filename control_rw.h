#ifndef CONTROL_RW_H
#define CONTROL_RW_H

enum class Politica { Lectores, Escritores, Fifo };
enum class Tipo { Lectora, Escritora };
enum class Accion { Pide, Entra, Sale };

struct AnotacionTraza {
    int hebra;
    Tipo tipo;
    Accion accion;
    long turno;
};

struct Registro {
    long version = 0;
    long doble_version = 0;
};

// Una sola definicion en rw.cpp; cada programa de prueba define la suya.
extern thread_local int id_hebra;

class ControlRW {
public:
    virtual ~ControlRW() = default;
    virtual void entrar_lectura() = 0;
    virtual void salir_lectura() = 0;
    virtual void entrar_escritura() = 0;
    virtual void salir_escritura() = 0;
};

#endif
