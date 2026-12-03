import argparse
import datetime
import json
from pathlib import Path
import subprocess


CASOS = [
    ("C1", 1, 1, 20, 500, 500),
    ("C2", 6, 2, 100, 200, 500),
    ("C3", 2, 6, 100, 500, 200),
    ("C4", 8, 8, 100, 0, 0),
    ("C5", 8, 1, 200, 1000, 100),
]
MODOS = [
    ("cond", "lectores"),
    ("cond", "escritores"),
    ("cond", "fifo"),
    ("atomic", "escritores"),
]
ENTEROS = [
    "operaciones_lectura", "operaciones_escritura", "operaciones_totales",
    "version_final", "doble_version_final", "inconsistencias",
    "violaciones_exclusion", "max_lectoras_simultaneas",
]
FALLOS = ["fallos_recurso_ocupado", "fallos_escritoras_esperando", "fallos_cas"]


def leer_salida(salida, modo, politica, L, E, K):
    valores = dict(linea.split("=", 1) for linea in salida.splitlines() if "=" in linea)
    if valores.get("modo") != modo or valores.get("politica") != politica:
        raise ValueError("El modo o la politica no coincide con el caso solicitado")
    if valores.get("correcto") != "SI":
        raise ValueError("La ejecucion no termino con correcto=SI")
    metricas = {nombre: int(valores[nombre]) for nombre in ENTEROS}
    metricas["correcto"] = valores["correcto"]
    esperados = {
        "operaciones_lectura": L * K, "operaciones_escritura": E * K,
        "operaciones_totales": (L + E) * K, "version_final": E * K,
        "doble_version_final": 2 * E * K, "inconsistencias": 0,
        "violaciones_exclusion": 0,
    }
    for nombre, esperado in esperados.items():
        if metricas[nombre] != esperado:
            raise ValueError(f"Invariante incorrecta: {nombre}")
    if not 1 <= metricas["max_lectoras_simultaneas"] <= L:
        raise ValueError("Maximo de lectoras fuera de rango")
    if modo == "cond":
        metricas["politica_ok"] = valores["politica_ok"]
        metricas["evidencia"] = int(valores["evidencia"])
        if metricas["politica_ok"] != "SI" or metricas["evidencia"] < 0:
            raise ValueError("Verificacion de traza incorrecta")
    else:
        metricas.update({nombre: int(valores[nombre]) for nombre in FALLOS})
        if any(metricas[n] < 0 for n in FALLOS):
            raise ValueError("Contador de fallos negativo")
        metricas["fallos_totales"] = sum(metricas[n] for n in FALLOS)
    return metricas


def main():
    parser = argparse.ArgumentParser(description="Ejecutar las 100 ejecuciones de E1")
    parser.add_argument("--ejecutable", required=True, type=Path)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--salida", type=Path,
                        default=Path(__file__).resolve().parent.parent / "resultados" / "e1.json")
    args = parser.parse_args()
    if args.salida.exists():
        parser.error("El archivo de resultados ya existe. Use otra ruta con --salida")
    ejecutable = args.ejecutable.resolve(strict=True)
    datos = {
        "estado": "en progreso",
        "fecha_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "commit": args.commit,
        "metodo": {"traza_cond": True, "repeticiones": 5, "orden": "Secuencial"},
        "ejecuciones": [],
    }

    def guardar():
        args.salida.parent.mkdir(parents=True, exist_ok=True)
        args.salida.write_text(json.dumps(datos, ensure_ascii=False, indent=2) + "\n",
                               encoding="utf-8")

    guardar()
    try:
        for caso, L, E, K, dl, de in CASOS:
            for repeticion in range(1, 6):
                for modo, politica in MODOS:
                    comando = [str(ejecutable), modo, politica, str(L), str(E),
                               str(K), str(dl), str(de)]
                    p = subprocess.run(comando, capture_output=True, text=True, timeout=60)
                    registro = {
                        "caso": caso, "modo": modo, "politica": politica,
                        "repeticion": repeticion,
                        "L": L, "E": E, "K": K, "dur_lec_us": dl, "dur_esc_us": de,
                        "comando": comando[1:], "codigo_salida": p.returncode,
                        "salida": p.stdout, "errores": p.stderr,
                    }
                    datos["ejecuciones"].append(registro)
                    guardar()
                    if p.returncode != 0:
                        raise RuntimeError(f"Fallo {caso}, {modo}, {politica}, repeticion {repeticion}")
                    registro["metricas"] = leer_salida(p.stdout, modo, politica, L, E, K)
                    guardar()
            print(f"{caso}: {len(datos['ejecuciones'])}/100 ejecuciones verificadas", flush=True)

        datos["estado"] = "completo"
    except Exception as error:
        datos["estado"] = "fallo"
        datos["error"] = str(error)
        raise
    finally:
        guardar()
    print(f"OK: 100 ejecuciones verificadas. Resultados: {args.salida}")


if __name__ == "__main__":
    main()