# Tarea 2: Lectores y escritores

Asignatura: Sistemas Operativos, 2026.

Integrantes: Martin Lara y Jocabed López.

Programa en C++ que simula el acceso de lectoras y escritoras a un registro compartido. Permite verificar el acceso y comparar los tiempos de espera y el consumo de CPU de dos implementaciones.

## Implementaciones y políticas

- `cond`: monitor con mutex y variables de condición. Admite prioridad de lectores, prioridad de escritores y FIFO.
- `atomic`: control con operaciones atómicas y CAS. Admite prioridad de escritores.

## Estructura

| Archivo o carpeta | Función |
| --- | --- |
| `rw.cpp` | Programa principal, hebras, registro compartido y mediciones. |
| `control_rw.h` | Interfaz y tipos comunes. |
| `monitor_rw.cpp`, `monitor_rw.h` | Monitor con las tres políticas. |
| `control_atomico_rw.cpp`, `control_atomico_rw.h` | Control atómico con prioridad de escritores. |
| `verificador.cpp`, `verificador.h` | Verificación de las trazas del monitor. |
| `Makefile` | Compilación del ejecutable `rw`. |
| `pruebas/` | Scripts para ejecutar E1, E2 y generar trazas. |
| `pruebas/resultados/` | Resultados guardados de E1 y E2. |
| `resultados/trazas/` | Trazas guardadas de las tres políticas y sus metadatos. |
| `readme.txt` | Instrucciones para ejecutar y reproducir las pruebas. |

## Compilación y ejecución

Requiere Linux o WSL, `make` y `g++` compatible con C++17 y hebras. Desde la raíz del repositorio:

```sh
make
```
