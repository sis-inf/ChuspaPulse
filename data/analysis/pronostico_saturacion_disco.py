#!/usr/bin/env python3
"""Pronóstico de saturación de disco (time-to-full) para ChuspaPulse.

Lee la serie histórica de uso de disco guardada en la base SQLite de
ChuspaPulse (tabla snapshots, columnas timestamp, disk_used y disk_total) y
ajusta una regresión lineal simple del espacio usado en función del tiempo.
Con la recta obtenida calcula:

  - la pendiente de crecimiento diario (bytes por día y puntos porcentuales
    por día),
  - el coeficiente de determinación R² del ajuste,
  - los días restantes y la fecha estimada para alcanzar el umbral indicado
    (90 % por defecto) y el 100 % de la capacidad.

Si la pendiente es menor o igual que cero informa que la tendencia es estable
o decreciente (sin riesgo de llenado). Si el disco ya superó un umbral lo
indica en lugar de estimar una fecha.

Solo usa la biblioteca estándar de Python (3.8 o superior). La base de datos
se abre en modo de solo lectura.

Códigos de salida:
  0  el informe se generó correctamente
  1  error de uso, de lectura o de base de datos
  2  no hay suficientes registros para ajustar la recta
"""

import argparse
import sqlite3
import sys
from datetime import datetime, timedelta, timezone
from pathlib import Path

SEGUNDOS_POR_DIA = 86400.0
GIB = 1024.0 ** 3
# Más allá de este número de días la estimación se considera irrelevante.
DIAS_MAXIMOS_REPORTADOS = 36500.0
# Por debajo de este R² el ajuste lineal es poco confiable.
R2_MINIMO_CONFIABLE = 0.5


def crear_parser():
    parser = argparse.ArgumentParser(
        prog="pronostico_saturacion_disco.py",
        description=(
            "Estima cuándo se llenará el disco a partir de la tendencia "
            "histórica guardada por ChuspaPulse en SQLite (regresión lineal "
            "simple)."
        ),
        epilog=(
            "Códigos de salida: 0 informe generado, 1 error, "
            "2 registros insuficientes."
        ),
    )
    parser.add_argument(
        "--db",
        default="chuspapulse.db",
        help="ruta de la base SQLite de ChuspaPulse (por defecto: chuspapulse.db)",
    )
    parser.add_argument(
        "--umbral",
        type=float,
        default=90.0,
        help="porcentaje de uso del disco a pronosticar, entre 1 y 99 "
             "(por defecto: 90). El 100 %% siempre se calcula.",
    )
    parser.add_argument(
        "--dias",
        type=float,
        default=0.0,
        help="usar solo los últimos N días de datos; 0 usa todo el historial "
             "(por defecto: 0)",
    )
    parser.add_argument(
        "--min-registros",
        type=int,
        default=10,
        help="mínimo de registros para ajustar la recta (por defecto: 10)",
    )
    return parser


def validar_argumentos(args):
    """Devuelve un mensaje de error si algún argumento es inválido."""
    if not 1.0 <= args.umbral <= 99.0:
        return "--umbral debe estar entre 1 y 99."
    if args.dias < 0:
        return "--dias no puede ser negativo."
    if args.min_registros < 2:
        return "--min-registros debe ser al menos 2."
    return None


def leer_serie(ruta_db, dias):
    """Lee (timestamp, disk_used, disk_total) en orden cronológico.

    Se descartan las filas sin capacidad de disco (disk_total igual a 0),
    que ChuspaPulse guarda cuando un snapshot no trae las métricas de disco.
    """
    ruta = Path(ruta_db)
    if not ruta.is_file():
        raise FileNotFoundError("no existe la base de datos: " + str(ruta))

    uri = ruta.resolve().as_uri() + "?mode=ro"
    conexion = sqlite3.connect(uri, uri=True)
    try:
        sql = ("SELECT timestamp, disk_used, disk_total FROM snapshots "
               "WHERE disk_total > 0")
        parametros = []
        if dias > 0:
            maximo = conexion.execute(
                "SELECT MAX(timestamp) FROM snapshots WHERE disk_total > 0"
            ).fetchone()[0]
            if maximo is not None:
                sql += " AND timestamp >= ?"
                parametros.append(maximo - dias * SEGUNDOS_POR_DIA)
        sql += " ORDER BY timestamp ASC"
        return conexion.execute(sql, parametros).fetchall()
    finally:
        conexion.close()


def regresion_lineal(xs, ys):
    """Ajusta y = a + b*x por mínimos cuadrados.

    Devuelve (pendiente, ordenada, r2). R² es None cuando no está definido
    (los valores de y son constantes). Lanza ValueError si todos los x son
    iguales.
    """
    n = len(xs)
    media_x = sum(xs) / n
    media_y = sum(ys) / n
    sxx = sum((x - media_x) ** 2 for x in xs)
    if sxx == 0:
        raise ValueError("todos los registros tienen el mismo instante")
    sxy = sum((x - media_x) * (y - media_y) for x, y in zip(xs, ys))
    syy = sum((y - media_y) ** 2 for y in ys)

    pendiente = sxy / sxx
    ordenada = media_y - pendiente * media_x
    if syy == 0:
        r2 = None
    else:
        residuos = sum((y - (ordenada + pendiente * x)) ** 2
                       for x, y in zip(xs, ys))
        r2 = 1.0 - residuos / syy
    return pendiente, ordenada, r2


def formatear_fecha(instante):
    return instante.strftime("%Y-%m-%d %H:%M UTC")


def estimar_umbral(nombre, porcentaje, ctx):
    """Devuelve las líneas del informe para un umbral dado."""
    capacidad = ctx["capacidad"]
    objetivo = capacidad * porcentaje / 100.0
    if ctx["usado_actual"] >= objetivo:
        return ["  %s: ya superado (uso actual %.1f %%)."
                % (nombre, ctx["pct_actual"])]
    if ctx["pendiente"] <= 0:
        return ["  %s: sin riesgo de llenado con la tendencia actual." % nombre]

    usado_ajustado = ctx["ordenada"] + ctx["pendiente"] * ctx["x_final"]
    dias = (objetivo - usado_ajustado) / ctx["pendiente"]
    if dias < 0:
        # La recta ya pasó por el umbral aunque el último dato real no.
        dias = 0.0
    if dias > DIAS_MAXIMOS_REPORTADOS:
        return ["  %s: más de 100 años (crecimiento prácticamente nulo)."
                % nombre]
    fecha = ctx["fin"] + timedelta(days=dias)
    return ["  %s: en %.1f días, hacia el %s."
            % (nombre, dias, formatear_fecha(fecha))]


def generar_informe(filas, umbral):
    """Construye el informe. Devuelve (lineas, codigo_de_salida)."""
    instantes = [f[0] for f in filas]
    inicio = datetime.fromtimestamp(instantes[0], tz=timezone.utc)
    fin = datetime.fromtimestamp(instantes[-1], tz=timezone.utc)
    capacidad = float(filas[-1][2])
    usado_actual = float(filas[-1][1])
    pct_actual = usado_actual / capacidad * 100.0

    xs = [(t - instantes[0]) / SEGUNDOS_POR_DIA for t in instantes]
    ys = [float(f[1]) for f in filas]
    try:
        pendiente, ordenada, r2 = regresion_lineal(xs, ys)
    except ValueError as error:
        return ["Error: no se puede ajustar la recta: %s." % error], 1

    lineas = [
        "Pronóstico de saturación de disco",
        "=================================",
        "Registros usados : %d" % len(filas),
        "Periodo          : %s  a  %s"
        % (formatear_fecha(inicio), formatear_fecha(fin)),
        "Uso actual       : %.2f GiB de %.2f GiB (%.1f %%)"
        % (usado_actual / GIB, capacidad / GIB, pct_actual),
        "",
        "Ajuste lineal",
        "-------------",
        "Pendiente        : %+.4f GiB/día (%+.4f puntos porcentuales/día)"
        % (pendiente / GIB, pendiente / capacidad * 100.0),
    ]
    if r2 is None:
        lineas.append("R² del ajuste    : no definido (el uso no varió)")
    else:
        lineas.append("R² del ajuste    : %.4f" % r2)
    lineas.append("")

    if pendiente < 0:
        lineas.append("Tendencia: decreciente (el uso del disco baja).")
    elif pendiente == 0:
        lineas.append("Tendencia: estable (el uso del disco no cambia).")
    else:
        lineas.append("Tendencia: creciente.")
    lineas.append("")

    contexto = {
        "capacidad": capacidad,
        "usado_actual": usado_actual,
        "pct_actual": pct_actual,
        "pendiente": pendiente,
        "ordenada": ordenada,
        "x_final": xs[-1],
        "fin": fin,
    }
    lineas.append("Estimación (a partir del último registro)")
    lineas.append("-----------------------------------------")
    lineas.extend(estimar_umbral("Umbral %g %%" % umbral, umbral, contexto))
    lineas.extend(estimar_umbral("Disco lleno (100 %)", 100.0, contexto))

    if r2 is not None and pendiente > 0 and r2 < R2_MINIMO_CONFIABLE:
        lineas.append("")
        lineas.append(
            "Aviso: el R² es bajo (%.2f); el crecimiento no es lineal y la "
            "estimación es poco confiable." % r2
        )
    return lineas, 0


def main(argv=None):
    args = crear_parser().parse_args(argv)
    problema = validar_argumentos(args)
    if problema:
        print("Error: " + problema, file=sys.stderr)
        return 1

    try:
        filas = leer_serie(args.db, args.dias)
    except FileNotFoundError as error:
        print("Error: %s." % error, file=sys.stderr)
        return 1
    except sqlite3.Error as error:
        print("Error de base de datos: %s." % error, file=sys.stderr)
        return 1

    if len(filas) < args.min_registros:
        print(
            "Registros insuficientes: hay %d con datos de disco y se "
            "necesitan al menos %d para ajustar la recta."
            % (len(filas), args.min_registros),
            file=sys.stderr,
        )
        return 2

    lineas, codigo = generar_informe(filas, args.umbral)
    destino = sys.stderr if codigo != 0 else sys.stdout
    print("\n".join(lineas), file=destino)
    return codigo


if __name__ == "__main__":
    sys.exit(main())
