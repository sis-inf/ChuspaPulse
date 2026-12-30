#!/usr/bin/env python3
"""Reporte de SLA y anomalías de muestreo para ChuspaPulse.

Lee la tabla snapshots de la base SQLite de ChuspaPulse (columnas timestamp,
cpu_usage, memory_total, memory_used, disk_total y disk_used) y genera un
resumen con:

  - la cantidad de snapshots y el rango temporal cubierto,
  - la cobertura de muestreo: snapshots observados frente a los esperados
    según el intervalo, y los huecos (gaps) entre snapshots consecutivos,
  - los picos de CPU, RAM y disco, con su promedio y la cantidad de muestras
    por encima de un umbral configurable.

El resumen se escribe en Markdown o en CSV según la extensión de --out (.csv
para CSV; cualquier otra para Markdown). Sin --out se imprime en Markdown por
la salida estándar.

Solo usa la biblioteca estándar de Python (3.8 o superior). La base de datos
se abre en modo de solo lectura.

Códigos de salida:
  0  el reporte se generó correctamente
  1  error de uso, de lectura o de base de datos (incluye BD inexistente)
  2  la base existe pero no tiene registros en snapshots
"""

import argparse
import csv
import sqlite3
import statistics
import sys
from datetime import datetime, timezone
from pathlib import Path

MAX_HUECOS_LISTADOS = 10


class ParserSLA(argparse.ArgumentParser):
    """Parser que termina con código 1 (y no 2) ante un error de uso."""

    def error(self, message):
        self.print_usage(sys.stderr)
        self.exit(1, f"{self.prog}: error: {message}\n")


def crear_parser():
    parser = ParserSLA(
        prog="exportar_reporte_sla.py",
        description=(
            "Genera un reporte de cobertura de muestreo, huecos y picos de "
            "CPU, RAM y disco a partir de la base SQLite de ChuspaPulse."
        ),
        epilog=(
            "Códigos de salida: 0 reporte generado, 1 error, "
            "2 base sin registros."
        ),
    )
    parser.add_argument(
        "--db",
        default="chuspapulse.db",
        help="ruta de la base SQLite de ChuspaPulse (por defecto: chuspapulse.db)",
    )
    parser.add_argument(
        "--out",
        default=None,
        help=(
            "archivo de salida: .csv para CSV, otra extensión para Markdown "
            "(por defecto: Markdown por la salida estándar)"
        ),
    )
    parser.add_argument(
        "--umbral-cpu", type=float, default=80.0,
        help="umbral de CPU en %% (por defecto: 80)",
    )
    parser.add_argument(
        "--umbral-ram", type=float, default=85.0,
        help="umbral de RAM en %% (por defecto: 85)",
    )
    parser.add_argument(
        "--umbral-disco", type=float, default=90.0,
        help="umbral de disco en %% (por defecto: 90)",
    )
    parser.add_argument(
        "--intervalo", type=float, default=None,
        help=(
            "intervalo esperado entre snapshots, en segundos "
            "(por defecto: la mediana de las diferencias observadas)"
        ),
    )
    parser.add_argument(
        "--tolerancia", type=float, default=1.5,
        help=(
            "una diferencia mayor que intervalo x tolerancia se considera "
            "hueco (por defecto: 1.5)"
        ),
    )
    return parser


def validar_argumentos(args):
    """Devuelve un mensaje de error o None si los argumentos son válidos."""
    for nombre in ("umbral_cpu", "umbral_ram", "umbral_disco"):
        valor = getattr(args, nombre)
        if not 0.0 <= valor <= 100.0:
            return f"--{nombre.replace('_', '-')} debe estar entre 0 y 100"
    if args.intervalo is not None and args.intervalo <= 0:
        return "--intervalo debe ser mayor que 0"
    if args.tolerancia < 1.0:
        return "--tolerancia debe ser mayor o igual que 1"
    return None


def fecha_utc(ts):
    try:
        return datetime.fromtimestamp(ts, tz=timezone.utc).strftime(
            "%Y-%m-%d %H:%M:%S"
        )
    except (OverflowError, OSError, ValueError):
        return str(ts)


def duracion_texto(segundos):
    segundos = int(round(segundos))
    horas, resto = divmod(segundos, 3600)
    minutos, seg = divmod(resto, 60)
    return f"{horas} h {minutos} min {seg} s"


def leer_snapshots(ruta):
    """Devuelve los snapshots ordenados por timestamp (solo lectura)."""
    uri = ruta.resolve().as_uri() + "?mode=ro"
    conexion = sqlite3.connect(uri, uri=True)
    try:
        return conexion.execute(
            "SELECT timestamp, cpu_usage, memory_total, memory_used, "
            "disk_total, disk_used FROM snapshots ORDER BY timestamp"
        ).fetchall()
    finally:
        conexion.close()


def porcentaje(usado, total):
    if usado is None or total is None or total <= 0:
        return None
    return 100.0 * usado / total


def resumir_serie(puntos, umbral):
    """Resume una serie de (timestamp, valor); ignora los valores None."""
    validos = [(ts, v) for ts, v in puntos if v is not None]
    if not validos:
        return None
    ts_max, v_max = max(validos, key=lambda p: p[1])
    return {
        "validos": len(validos),
        "maximo": v_max,
        "momento": ts_max,
        "promedio": sum(v for _, v in validos) / len(validos),
        "sobre_umbral": sum(1 for _, v in validos if v > umbral),
    }


def analizar(filas, args):
    n = len(filas)
    primero = filas[0][0]
    ultimo = filas[-1][0]
    duracion = ultimo - primero

    diferencias = [b[0] - a[0] for a, b in zip(filas, filas[1:])]
    positivas = [d for d in diferencias if d > 0]

    intervalo = args.intervalo
    if intervalo is None and positivas:
        intervalo = statistics.median(positivas)

    huecos = []
    esperados = None
    cobertura = None
    if intervalo:
        limite = intervalo * args.tolerancia
        huecos = [
            (a[0], b[0], b[0] - a[0])
            for a, b in zip(filas, filas[1:])
            if b[0] - a[0] > limite
        ]
        esperados = int(duracion // intervalo) + 1
        cobertura = min(100.0, 100.0 * n / esperados)

    series = {
        "CPU": resumir_serie([(f[0], f[1]) for f in filas], args.umbral_cpu),
        "RAM": resumir_serie(
            [(f[0], porcentaje(f[3], f[2])) for f in filas], args.umbral_ram
        ),
        "Disco": resumir_serie(
            [(f[0], porcentaje(f[5], f[4])) for f in filas], args.umbral_disco
        ),
    }
    umbrales = {
        "CPU": args.umbral_cpu,
        "RAM": args.umbral_ram,
        "Disco": args.umbral_disco,
    }

    return {
        "n": n,
        "primero": primero,
        "ultimo": ultimo,
        "duracion": duracion,
        "intervalo": intervalo,
        "tolerancia": args.tolerancia,
        "esperados": esperados,
        "cobertura": cobertura,
        "huecos": huecos,
        "series": series,
        "umbrales": umbrales,
    }


def filas_resumen(r, ruta_db):
    """Lista de (seccion, indicador, valor) común a Markdown y CSV."""
    filas = [
        ("resumen", "base_de_datos", str(ruta_db)),
        ("resumen", "snapshots", r["n"]),
        ("resumen", "primer_snapshot_utc", fecha_utc(r["primero"])),
        ("resumen", "ultimo_snapshot_utc", fecha_utc(r["ultimo"])),
        ("resumen", "rango_cubierto", duracion_texto(r["duracion"])),
    ]

    if r["intervalo"]:
        filas += [
            ("cobertura", "intervalo_esperado_s", f"{r['intervalo']:.2f}"),
            ("cobertura", "tolerancia", f"{r['tolerancia']:.2f}"),
            ("cobertura", "snapshots_esperados", r["esperados"]),
            ("cobertura", "snapshots_observados", r["n"]),
            ("cobertura", "cobertura_pct", f"{r['cobertura']:.2f}"),
            ("cobertura", "huecos", len(r["huecos"])),
            (
                "cobertura",
                "tiempo_total_en_huecos",
                duracion_texto(sum(h[2] for h in r["huecos"])),
            ),
            (
                "cobertura",
                "hueco_mas_largo",
                duracion_texto(max((h[2] for h in r["huecos"]), default=0)),
            ),
        ]
    else:
        filas.append(
            ("cobertura", "estado",
             "sin datos suficientes para estimar el intervalo "
             "(se necesitan al menos 2 timestamps distintos)")
        )

    for nombre, serie in r["series"].items():
        umbral = r["umbrales"][nombre]
        if serie is None:
            filas.append(("picos", nombre, "sin datos (total en 0 o ausente)"))
            continue
        filas += [
            ("picos", f"{nombre}_maximo_pct", f"{serie['maximo']:.2f}"),
            ("picos", f"{nombre}_momento_utc", fecha_utc(serie["momento"])),
            ("picos", f"{nombre}_promedio_pct", f"{serie['promedio']:.2f}"),
            ("picos", f"{nombre}_umbral_pct", f"{umbral:.2f}"),
            ("picos", f"{nombre}_muestras_sobre_umbral", serie["sobre_umbral"]),
        ]
    return filas


def generar_markdown(r, ruta_db):
    titulos = {
        "resumen": "Resumen de snapshots",
        "cobertura": "Cobertura de muestreo",
        "picos": "Picos de CPU, RAM y disco",
    }
    lineas = [
        "# Reporte SLA de ChuspaPulse",
        "",
        f"Generado: {fecha_utc(datetime.now(timezone.utc).timestamp())} UTC",
        "",
    ]
    seccion_actual = None
    for seccion, indicador, valor in filas_resumen(r, ruta_db):
        if seccion != seccion_actual:
            if seccion_actual is not None:
                lineas.append("")
            lineas += [f"## {titulos[seccion]}", "", "| Indicador | Valor |",
                       "| :--- | :--- |"]
            seccion_actual = seccion
        lineas.append(f"| {indicador} | {valor} |")

    lineas += ["", "## Huecos de muestreo", ""]
    if not r["huecos"]:
        lineas.append("No se detectaron huecos.")
    else:
        mayores = sorted(r["huecos"], key=lambda h: h[2], reverse=True)
        lineas += ["| Inicio (UTC) | Fin (UTC) | Duración |",
                   "| :--- | :--- | :--- |"]
        for inicio, fin, dur in mayores[:MAX_HUECOS_LISTADOS]:
            lineas.append(
                f"| {fecha_utc(inicio)} | {fecha_utc(fin)} | "
                f"{duracion_texto(dur)} |"
            )
        if len(mayores) > MAX_HUECOS_LISTADOS:
            lineas += ["", f"Se muestran los {MAX_HUECOS_LISTADOS} huecos "
                           f"más largos de {len(mayores)}."]
    return "\n".join(lineas) + "\n"


def escribir_csv(r, ruta_db, destino):
    escritor = csv.writer(destino, lineterminator="\n")
    escritor.writerow(["seccion", "indicador", "valor"])
    for fila in filas_resumen(r, ruta_db):
        escritor.writerow(fila)
    for inicio, fin, dur in sorted(r["huecos"], key=lambda h: h[2],
                                   reverse=True)[:MAX_HUECOS_LISTADOS]:
        escritor.writerow(
            ["hueco", f"{fecha_utc(inicio)} -> {fecha_utc(fin)}", f"{dur:.0f}"]
        )


def main(argv=None):
    args = crear_parser().parse_args(argv)

    error = validar_argumentos(args)
    if error:
        print(f"Error: {error}", file=sys.stderr)
        return 1

    ruta_db = Path(args.db)
    if not ruta_db.is_file():
        print(f"Error: la base de datos no existe: {ruta_db}", file=sys.stderr)
        return 1

    try:
        filas = leer_snapshots(ruta_db)
    except sqlite3.Error as exc:
        print(
            f"Error: no se pudo leer la tabla snapshots de {ruta_db} ({exc}). "
            "¿Es una base de datos de ChuspaPulse?",
            file=sys.stderr,
        )
        return 1

    if not filas:
        print(
            f"La base {ruta_db} existe pero no tiene registros en snapshots. "
            "Ejecuta ChuspaPulse en modo continuo para generar datos.",
            file=sys.stderr,
        )
        return 2

    resultado = analizar(filas, args)

    if args.out is None:
        sys.stdout.write(generar_markdown(resultado, ruta_db))
        return 0

    ruta_out = Path(args.out)
    try:
        if ruta_out.suffix.lower() == ".csv":
            with open(ruta_out, "w", encoding="utf-8", newline="") as f:
                escribir_csv(resultado, ruta_db, f)
        else:
            ruta_out.write_text(
                generar_markdown(resultado, ruta_db), encoding="utf-8"
            )
    except OSError as exc:
        print(f"Error: no se pudo escribir {ruta_out}: {exc}", file=sys.stderr)
        return 1

    print(f"Reporte escrito en {ruta_out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())