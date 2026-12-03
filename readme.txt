
Tarea 2: Lectores y escritores - Sistemas Operativos, 2026

Requisitos: Linux o WSL, make y g++ compatible con C++17.
Los scripts de pruebas requieren Python 3, sin paquetes adicionales.
Ejecutar los comandos desde la raiz del repositorio en una terminal de Linux o WSL.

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
  ./rw cond escritores 6 2 100 200 500
  ./rw cond fifo 6 2 100 200 500
  ./rw atomic escritores 6 2 100 200 500
  ./rw cond escritores 6 2 100 200 500 notraza

Repetir E1 automaticamente:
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

Repetir E2 automaticamente:
  make
  python3 pruebas/ejecutar_e2.py --ejecutable ./rw --commit "$(git rev-parse HEAD)"

El script realiza 50 ejecuciones y guarda las salidas y los promedios en
resultados/e2.json, excluido de Git. No sobrescribe resultados existentes.
Para otra ejecución, indicar una ruta nueva con --salida resultados/e2_otro.json.

Generar trazas de las tres politicas del monitor con el caso C5 de E1:
  python3 pruebas/generar_trazas.py --ejecutable ./rw --commit "$(git rev-parse HEAD)" --salida resultados/trazas_nuevas

El script guarda tres archivos TSV y metadata.json con los resultados y las huellas SHA-256.
Las trazas publicadas estan en resultados/trazas/. Las nuevas carpetas trazas_* se ignoran.
Si el destino ya existe, elegir otro nombre con --salida.

Resultados publicados:
  pruebas/resultados/resultados_e1.json: 100 ejecuciones, commit 8f5c2b1.
  pruebas/resultados/resultados_e2.json: 50 ejecuciones, commit 1aac302.

Cada JSON conserva la version evaluada. Volver a ejecutar los scripts evalua la version
actual, sin reemplazar estos archivos. Los tiempos y el orden de las trazas pueden variar.

Eliminar el ejecutable generado:
  make clean
