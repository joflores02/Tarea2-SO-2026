Tarea 2: Lectores y escritores - Sistemas Operativos, 2026
Proyecto en desarrollo.

Requisitos: Linux o WSL, make y g++ compatible con C++17.

Compilar:
  make

Ejecutar:
  ./rw <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]

Combinaciones disponibles: cond lectores y atomic escritores.
L y E: cantidades de lectoras y escritoras, ambas al menos 1 y con suma hasta 1000.
K: operaciones por hebra, al menos 1.
Duraciones: microsegundos, al menos 0. Con 0 no se realiza pausa.
notraza: desactiva el registro de la traza en el modo cond.

Ejemplos:
  ./rw cond lectores 6 2 100 200 500
  ./rw atomic escritores 6 2 100 200 500

Eliminar el ejecutable generado:
  make clean
