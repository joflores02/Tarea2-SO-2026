import argparse
import csv
import datetime
import hashlib
import json
import os
from pathlib import Path
import subprocess

from ejecutar_e1 import CASOS, leer_salida


POLITICAS = ("lectores", "escritores", "fifo")


def main():
    parser = argparse.ArgumentParser(description="Generar trazas para el anexo de E1")
    parser.add_argument("--ejecutable", required=True, type=Path)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--salida", type=Path,
                        default=Path(__file__).resolve().parent.parent / "resultados" / "trazas")
    args = parser.parse_args()
    if args.salida.exists():
        parser.error("El directorio ya existe. Use otra ruta con --salida")
    ejecutable = args.ejecutable.resolve(strict=True)
    salida = args.salida.resolve()
    salida.mkdir(parents=True, exist_ok=False)

    # C5 permite observar las tres politicas con varias lectoras.
    caso, L, E, K, dl, de = next(c for c in CASOS if c[0] == "C5")
    datos = {
        "estado": "en progreso",
        "fecha_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "commit": args.commit,
        "sha256_ejecutable": hashlib.sha256(ejecutable.read_bytes()).hexdigest(),
        "ejecuciones": [],
    }

    def guardar():
        (salida / "metadata.json").write_text(
            json.dumps(datos, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    guardar()
    try:
        for politica in POLITICAS:
            archivo = salida / f"{politica}.tsv"
            comando = [str(ejecutable), "cond", politica, str(L), str(E),
                       str(K), str(dl), str(de)]
            entorno = os.environ.copy()
            entorno["RW_TRAZA_ARCHIVO"] = str(archivo)
            p = subprocess.run(comando, env=entorno, capture_output=True,
                               text=True, timeout=60)
            registro = {
                "fecha_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
                "caso": caso, "modo": "cond", "politica": politica,
                "comando": comando[1:], "archivo": archivo.name,
                "codigo_salida": p.returncode, "salida": p.stdout,
                "errores": p.stderr,
            }
            datos["ejecuciones"].append(registro)
            guardar()
            if p.returncode != 0:
                raise RuntimeError(f"Fallo {politica}: {p.stderr}")
            metricas = leer_salida(p.stdout, "cond", politica, L, E, K)
            registro["metricas"] = metricas
            if not archivo.is_file():
                raise RuntimeError("No se exporto la traza. Revise RW_TRAZA_ARCHIVO en rw.cpp")
            with archivo.open(encoding="utf-8", newline="") as f:
                lector = csv.DictReader(f, delimiter="\t")
                if lector.fieldnames != ["anotacion", "hebra", "tipo", "accion", "turno"]:
                    raise ValueError(f"Cabecera de traza incorrecta: {politica}")
                cantidad = 0
                for fila in lector:
                    if int(fila["anotacion"]) != cantidad:
                        raise ValueError(f"Indice de traza incorrecto: {politica}")
                    cantidad += 1
            if cantidad != 3 * (L + E) * K:
                raise ValueError(f"Traza incompleta: {politica}")
            registro["anotaciones"] = cantidad
            registro["sha256_traza"] = hashlib.sha256(archivo.read_bytes()).hexdigest()
            guardar()
            print(f"{politica}: {cantidad} anotaciones, evidencia={metricas['evidencia']}", flush=True)
            if metricas["evidencia"] == 0:
                print("Aviso: no se observo el indicador; repita en otro directorio.", flush=True)
        datos["estado"] = "completo"
    except Exception as error:
        datos["estado"] = "fallo"
        datos["error"] = str(error)
        raise
    finally:
        guardar()
    print(f"OK: trazas guardadas en {salida}")


if __name__ == "__main__":
    main()
