# Tarea2-SO-2026

Tarea 2: Lectores y escritores (C++17).
Contiene la base común y `rw.cpp` con R1 y R2. Las implementaciones de los
controles están pendientes.

## Reparto e interfaces

| Archivo | Contrato | Responsable de la futura implementación |
| --- | --- | --- |
| `control_rw.h` | `ControlRW`, `Politica`, `Tipo`, `Accion`, `AnotacionTraza`, `Registro` e `id_hebra` | Compartido |
| `monitor_rw.h` | API de `MonitorRW` y miembros mínimos del enunciado | Bloque 1: R3-R7 |
| `verificador.h` | Firma de `verificar_traza` y su resultado | Bloque 1: R6 |
| `control_atomico_rw.h` | API de `ControlAtomicoRW` | Bloque 2: R8-R10 |

El bloque 2 desarrolla R1 y R2 en `rw.cpp`. Los nombres de las
futuras unidades `monitor_rw.cpp`, `control_atomico_rw.cpp` y
`verificador.cpp` siguen el ejemplo de compilación del enunciado; no se
crean en esta etapa.

## Acuerdos de integración

- Las hebras reciben un `ControlRW&` y usan los cuatro métodos sin argumentos
  del enunciado. El `Registro` y el trabajo simulado quedan fuera del control,
  entre la entrada y la salida correspondientes. Los controles no reciben
  ni poseen el registro.
- `rw.cpp` definirá una sola vez la variable global `thread_local int id_hebra`.
  Cada hebra asignará su identificador lógico único antes de llamar al control
  y lo mantendrá durante su ejecución. La cabecera solo
  declara la variable con `extern`, para evitar definiciones duplicadas.
- `AnotacionTraza` conserva los campos y tipos del PDF; `turno` corresponde
  al turno FIFO o a -1 en las otras políticas. `obtener_traza()` conserva la
  firma original y devuelve una copia; se consumirá después de los `join()`.
- Se propone `MonitorRW::configurar_traza(bool habilitada)` para conectar
  `notraza` de R1 con R6 sin cambiar el constructor del enunciado. El monitor
  se construirá con traza habilitada; el programa podrá desactivarla antes
  de lanzar las hebras. Deshabilitada, no registrará anotaciones. Este método
  también deberá adquirir el mutex al implementarse, como todo método público
  del monitor.
- El PDF nombra `verificar_traza(traza, politica)` sin fijar su retorno.
  Se propone `ResultadoVerificacion { bool politica_ok; long evidencia; }`
  para devolver los dos valores que necesita el resumen. El verificador
  recibirá la traza por referencia constante y, si detecta una violación,
  informará en `std::cerr` el índice de la anotación (desde 0) y la regla.
  Con `notraza` se omitirá la verificación; no se presentará una traza
  desactivada como evidencia de corrección.
- `ControlAtomicoRW` se construirá sin parámetros: solo corresponde a
  `atomic escritores`. R1 validará las combinaciones antes de construir el
  control. El estado atómico, los contadores por hebra de R10 y los
  diagnósticos de R2 quedan a cargo del bloque 2; no requieren otra API
  compartida con el bloque 1.

## Desarrollo y pruebas independientes

El bloque 1 podrá enlazar sus pruebas con `monitor_rw.cpp` y `verificador.cpp`,
sin `rw.cpp` ni `control_atomico_rw.cpp`. Su programa de prueba tendrá su
propio `main()` y la única definición de `thread_local int id_hebra`.

El bloque 2 podrá probar `control_atomico_rw.cpp` con su propio `main()`, sin
el monitor ni el verificador. Para desarrollar el código común de hebras
podrá usar un doble de prueba de `ControlRW` en su ejecutable de prueba.
Cada prueba con `main()` se enlazará por separado del futuro ejecutable `rw`.

## R1

`rw.cpp` valida el modo, la política, las cantidades, las duraciones y el
argumento opcional `notraza`. También comprueba que `2EK` y `(L + E)K` quepan
en un `long`, crea las hebras y espera a todas las que logró crear.

Cada hebra hace `K` entradas y salidas por el control, y simula el trabajo
con la duración indicada.

Se puede comprobar la compilación de este archivo por separado:

```sh
g++ -std=c++17 -Wall -Wextra -pthread -c rw.cpp -o /tmp/rw.o
```

Para enlazar y ejecutar el programa real todavía faltan las definiciones de
`MonitorRW` y `ControlAtomicoRW`. El estado privado de cada control se
completará en su bloque manteniendo la API común.

## R2

Hay un solo `Registro`, con ambos campos inicializados en cero. Las escritoras
incrementan `version` y luego asignan `doble_version = 2 * version`. Las lectoras
leen ambos campos y cuentan una inconsistencia si no se cumple esa igualdad.

El mismo código sirve para ambos controles mediante `ControlRW&`. El registro
y las pausas se usan entre `entrar_*()` y `salir_*()`, fuera de los métodos del
control. Si la duración es cero, no se llama a `sleep_for()`.

`Diagnostico` agrupa contadores atómicos de lectoras y escritoras activas,
máximo de lectoras simultáneas, inconsistencias y violaciones de exclusión.
Se actualizan después de entrar y antes de salir; no deciden la admisión.
El CAS que actualiza el máximo solo evita perder actualizaciones del contador.

Después de todos los `join()` se comprueban `version_final = E*K`,
`doble_version_final = 2*E*K`, cero inconsistencias, cero violaciones de
exclusión y cero hebras activas. Se muestran esos resultados y `correcto=SI/NO`;
si la comprobación falla, el programa termina con código 1.
