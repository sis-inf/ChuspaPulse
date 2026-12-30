# Ejecución del checklist de verificación y límites en Windows

- **Issue:** #2128
- **Checklist:** `tests/manuales/checklists/checklist-windows.md`
- **Ejecutado por:** pabloalonzo-cloud
- **Fecha:** 24/12/2026
- **Commit probado:** `ded51d0` (`dev`)

## Entorno

| Elemento | Versión |
|---|---|
| Sistema operativo | Windows 11 (10.0.22000.2538) |
| CMake | 4.4.4 |
| Compilador C++17 | g++ 16.2.0 (WinLibs MinGW-w64) |
| Git | 2.55.0.windows.5 |

## Ajustes respecto al checklist

- Se usó `-G "MinGW Makefiles"` porque no hay Visual Studio.
- Se usó `-DSQLITECPP_RUN_CPPLINT=OFF`: `cpplint.py` de SQLiteCpp importa `sre_compile`, que no existe en Python 3.15.
- Con g++ 8.1.0 la compilación falló por errores en `std::filesystem` del propio compilador. Los intentos están en los archivos `*-mingw810.txt`.

## Resumen

9 casos ejecutados: 4 Pasa, 5 Falla, 0 Bloqueado.

## Resultados

Las evidencias están en `tests/manuales/evidencias/checklist-windows/`.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| :--- | :--- | :--- | :--- | :--- |
| PULSE-CHK-WIN-01 | Configura con código 0, con los ajustes indicados | Pasa | `PULSE-CHK-WIN-01.txt` | |
| PULSE-CHK-WIN-02 | Compila y genera `build-win\bin\chuspapulse.exe` | Pasa | `PULSE-CHK-WIN-02.txt` | |
| PULSE-CHK-WIN-03 | `--help` y `--version` salen con 0 | Pasa | `PULSE-CHK-WIN-03.txt` | |
| PULSE-CHK-WIN-04 | `--once --metrics cpu` aborta al leer `/proc/net/dev` | Falla | `PULSE-CHK-WIN-04.txt` | #2176 |
| PULSE-CHK-WIN-05 | `--metrics uptime` se rechaza; sin el filtro, `--once` aborta | Falla | `PULSE-CHK-WIN-05.txt` | #2176, #2178 |
| PULSE-CHK-WIN-06 | `/health` responde 200 en JSON; `/metrics` responde 200 en texto Prometheus y sin `uptime` | Falla | `PULSE-CHK-WIN-06.txt` | #2178 |
| PULSE-CHK-WIN-07 | `--metrics disk` aborta; `memory,network` se rechaza de forma controlada | Falla | `PULSE-CHK-WIN-07.txt` | #2176 |
| PULSE-CHK-WIN-08 | Las tres entradas inválidas se rechazan con código 1 | Pasa | `PULSE-CHK-WIN-08.txt` | |
| PULSE-CHK-WIN-09 | La segunda instancia sigue en ejecución y dice escuchar en el puerto 8085 | Falla | `PULSE-CHK-WIN-09.txt` | #2177 |
