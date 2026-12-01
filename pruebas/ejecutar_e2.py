import argparse
import datetime
import json
import math
import os
from pathlib import Path
import platform
import statistics
import subprocess


CASOS = [
    ("C1", 1, 1, 20, 500, 500),
    ("C2", 6, 2, 100, 200, 500),
    ("C3", 2, 6, 100, 500, 200),
    ("C4", 8, 8, 10000, 0, 0),
    ("C5", 8, 1, 200, 1000, 100),
]
ENTEROS = [
    "operaciones_lectura", "operaciones_escritura", "operaciones_totales",
    "version_final", "doble_version_final", "inconsistencias",
    "violaciones_exclusion", "max_lectoras_simultaneas",
]
TIEMPOS = [
    "tiempo_pared_ms", "tiempo_cpu_ms", "espera_lectoras_prom_us",
    "espera_lectoras_max_us", "espera_escritoras_prom_us", "espera_escritoras_max_us",
]
FALLOS = ["fallos_recurso_ocupado", "fallos_escritoras_esperando", "fallos_cas"]


def leer_salida(salida, modo, L, E, K):
    valores = dict(linea.split("=", 1) for linea in salida.splitlines() if "=" in linea)
    if valores.get("modo") != modo or valores.get("politica") != "escritores":
        raise ValueError("El modo o la politica no coincide con el caso solicitado")
    if valores.get("correcto") != "SI":
        raise ValueError("La ejecucion no termino con correcto=SI")
    metricas = {nombre: int(valores[nombre]) for nombre in ENTEROS}
    metricas.update({nombre: float(valores[nombre]) for nombre in TIEMPOS})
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
    if not all(math.isfinite(metricas[n]) and metricas[n] >= 0 for n in TIEMPOS):
        raise ValueError("Tiempo negativo o no finito")
    for tipo in ["lectoras", "escritoras"]:
        if metricas[f"espera_{tipo}_prom_us"] > metricas[f"espera_{tipo}_max_us"] + 0.001:
            raise ValueError("La espera promedio supera al maximo")
        if metricas[f"espera_{tipo}_max_us"] > metricas["tiempo_pared_ms"] * 1000 + 1:
            raise ValueError("La espera supera a la region total medida")
    if modo == "atomic":
        metricas.update({nombre: int(valores[nombre]) for nombre in FALLOS})
        if any(metricas[n] < 0 for n in FALLOS):
            raise ValueError("Contador de fallos negativo")
        metricas["fallos_totales"] = sum(metricas[n] for n in FALLOS)
    return metricas


def main():
    parser = argparse.ArgumentParser(description="Ejecutar los 50 casos de E2")
    parser.add_argument("--ejecutable", required=True, type=Path)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--salida", type=Path,
                        default=Path(__file__).resolve().parent.parent / "resultados" / "e2.json")
    args = parser.parse_args()
    if args.salida.exists():
        parser.error("El archivo de resultados ya existe. Use otra ruta con --salida")
    ejecutable = args.ejecutable.resolve(strict=True)
    cpu = next((l.split(":", 1)[1].strip() for l in
                Path("/proc/cpuinfo").read_text().splitlines()
                if l.startswith("model name")), "no disponible")
    datos = {
        "estado": "en progreso",
        "fecha_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "commit": args.commit,
        "entorno": {
            "sistema": platform.platform(), "cpu": cpu,
            "cpus_logicas": os.cpu_count(),
            "cpus_disponibles": len(os.sched_getaffinity(0)),
            "compilador": subprocess.check_output(["g++", "--version"], text=True).splitlines()[0],
            "makefile": (ejecutable.parent / "Makefile").read_text(),
        },
        "metodo": {
            "politica": "escritores", "traza": False, "repeticiones": 5,
            "orden": "Secuencial. Se alterna el primer modo en cada repeticion",
            "maximos": "El resumen promedia los maximos de cada ejecucion",
        },
        "ejecuciones": [], "resumen": [],
    }

    def guardar():
        args.salida.parent.mkdir(parents=True, exist_ok=True)
        args.salida.write_text(json.dumps(datos, ensure_ascii=False, indent=2) + "\n",
                               encoding="utf-8")

    guardar()
    try:
        for caso, L, E, K, dl, de in CASOS:
            for repeticion in range(1, 6):
                modos = ["cond", "atomic"] if repeticion % 2 else ["atomic", "cond"]
                for modo in modos:
                    comando = [str(ejecutable), modo, "escritores", str(L), str(E),
                               str(K), str(dl), str(de), "notraza"]
                    p = subprocess.run(comando, capture_output=True, text=True, timeout=60)
                    registro = {
                        "caso": caso, "modo": modo, "repeticion": repeticion,
                        "L": L, "E": E, "K": K, "dur_lec_us": dl, "dur_esc_us": de,
                        "comando": comando[1:], "codigo_salida": p.returncode,
                        "salida": p.stdout, "errores": p.stderr,
                    }
                    datos["ejecuciones"].append(registro)
                    guardar()
                    if p.returncode != 0:
                        raise RuntimeError(f"Fallo {caso}, {modo}, repeticion {repeticion}")
                    registro["metricas"] = leer_salida(p.stdout, modo, L, E, K)
                    guardar()
            print(f"{caso}: {len(datos['ejecuciones'])}/50 ejecuciones verificadas", flush=True)

        for caso, *_ in CASOS:
            for modo in ["cond", "atomic"]:
                grupo = [r["metricas"] for r in datos["ejecuciones"]
                         if r["caso"] == caso and r["modo"] == modo]
                resumen = {"caso": caso, "modo": modo, "repeticiones": len(grupo), "metricas": {}}
                for nombre in grupo[0]:
                    valores = [r[nombre] for r in grupo]
                    resumen["metricas"][nombre] = {
                        "media": statistics.mean(valores), "minimo": min(valores),
                        "maximo": max(valores), "desviacion_estandar": statistics.stdev(valores),
                    }
                datos["resumen"].append(resumen)
        datos["estado"] = "completo"
    except Exception as error:
        datos["estado"] = "fallo"
        datos["error"] = str(error)
        raise
    finally:
        guardar()
    print(f"OK: 50 ejecuciones verificadas. Resultados: {args.salida}")


if __name__ == "__main__":
    main()
