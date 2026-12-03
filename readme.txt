
Tarea 2: Lectores y escritores - Sistemas Operativos, 2026

Requisitos: Linux o WSL, make y g++ compatible con C++17.

Compilar:
  make

Ejecutar:
  ./rw <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]

Combinaciones disponibles: cond lectores, cond escritores, cond fifo y atomic escritores.
L y E: cantidades de lectoras y escritoras, ambas al menos 1 y con suma hasta 1000.
K: operaciones por hebra, al menos 1.
Duraciones: microsegundos, al menos 0. Con 0 no se realiza pausa.
notraza: desactiva el registro de la traza en el modo cond.

Ejemplos:
  ./rw cond lectores 6 2 100 200 500
  ./rw atomic escritores 6 2 100 200 500

Repetir E1 automáticamente (requiere Python 3, sin paquetes adicionales):
  make
  python3 pruebas/ejecutar_e1.py --ejecutable ./rw --commit "$(git rev-parse HEAD)"

El script realiza 100 ejecuciones (cinco casos, cuatro combinaciones y cinco repeticiones),
con traza habilitada en el modo cond, y guarda los resultados en resultados/e1.json,
excluido de Git. No sobrescribe resultados existentes.
Para otra ejecución, indicar una ruta nueva con --salida resultados/e1_otro.json.

Mediciones E2: usar notraza y repetir cada caso cinco veces.
Comparar cond escritores y atomic escritores en el mismo equipo.
Para el caso 8 lectoras, 8 escritoras y duraciones 0, usar K = 10000.
Se muestran tiempos de pared y CPU en ms y esperas promedio y máximas en us.
El tiempo de CPU incluye a todas las hebras del proceso.

Repetir E2 automáticamente (requiere Python 3, sin paquetes adicionales):
  make
  python3 pruebas/ejecutar_e2.py --ejecutable ./rw --commit "$(git rev-parse HEAD)"

El script realiza 50 ejecuciones y guarda las salidas y los promedios en
resultados/e2.json, excluido de Git. No sobrescribe resultados existentes.
Para otra ejecución, indicar una ruta nueva con --salida resultados/e2_otro.json.

Adicionalmente existe el script generar_trazas.py que es una version reducida de E1 para extrer trazas de E5 para evidenciar las politicas

Eliminar el ejecutable generado:
  make clean
