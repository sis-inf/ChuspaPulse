# Licencias de terceros

ChuspaPulse se distribuye bajo la licencia MIT. Este documento lista las
dependencias C++ que `cmake/Dependencies.cmake` descarga con FetchContent,
con su versión fijada, licencia y obligaciones al distribuir binarios.

## Resumen

| Librería | Versión | Licencia | Compatible con MIT | Uso |
|---|---|---|---|---|
| cpp-httplib | v0.15.3 | MIT | Sí | Servidor HTTP |
| nlohmann/json | v3.11.3 | MIT | Sí | JSON |
| toml++ | v3.4.0 | MIT | Sí | Lectura de TOML |
| SQLiteCpp | 3.3.1 | MIT | Sí | Envoltorio C++ de SQLite |
| SQLite (incluido en SQLiteCpp) | incluida en SQLiteCpp 3.3.1 | Dominio público | Sí | Almacenamiento |
| GoogleTest | v1.14.0 | BSD-3-Clause | Sí | Solo pruebas |

## Detalle

### cpp-httplib v0.15.3
- Licencia: MIT. Texto oficial: https://github.com/yhirose/cpp-httplib/blob/v0.15.3/LICENSE
- Obligación: conservar el aviso de copyright y el texto de la licencia al distribuir.

### nlohmann/json v3.11.3
- Licencia: MIT. Texto oficial: https://github.com/nlohmann/json/blob/v3.11.3/LICENSE.MIT
- Obligación: conservar el aviso de copyright y el texto de la licencia al distribuir.

### toml++ v3.4.0
- Licencia: MIT. Texto oficial: https://github.com/marzer/tomlplusplus/blob/v3.4.0/LICENSE
- Obligación: conservar el aviso de copyright y el texto de la licencia al distribuir.

### SQLiteCpp 3.3.1
- Licencia: MIT. Texto oficial: https://github.com/SRombauts/SQLiteCpp/blob/3.3.1/LICENSE.txt
- Obligación: conservar el aviso de copyright y el texto de la licencia al distribuir.

### SQLite (incluido en SQLiteCpp)
- Licencia: dominio público. Declaración oficial: https://www.sqlite.org/copyright.html
- Obligación: ninguna.

### GoogleTest v1.14.0
- Licencia: BSD-3-Clause. Texto oficial: https://github.com/google/googletest/blob/v1.14.0/LICENSE
- Solo se descarga con `CHUSPAPULSE_BUILD_TESTS`; no forma parte del binario distribuido.
- Si se llegara a distribuir, hay que incluir el aviso de copyright, la lista de condiciones y la exención de responsabilidad de BSD-3-Clause en la documentación u otros materiales que acompañen la distribución, y no usar el nombre de los autores para promocionar el producto.

## Binarios enlazados estáticamente

Al enlazar estáticamente, el código de estas librerías queda dentro del
ejecutable. **Distribuir solo este archivo no basta**: contiene resúmenes y
enlaces, pero no los avisos de copyright ni los textos completos de licencia
que exigen las licencias de las librerías.

Al distribuir un binario de ChuspaPulse que incluya estas librerías:

- **Librerías MIT** (cpp-httplib, nlohmann/json, toml++ y SQLiteCpp): se deben
  incluir sus avisos de copyright y el texto del permiso MIT.
- **GoogleTest (BSD-3-Clause)**: solo aplica si se distribuye (hoy solo se
  descarga con `CHUSPAPULSE_BUILD_TESTS`). En ese caso se deben incluir también
  el aviso de copyright, la lista de condiciones y la exención de
  responsabilidad de BSD-3-Clause en la documentación u otros materiales.
- **SQLite**: dominio público, sin obligaciones.

Estos textos deben acompañar al binario como archivos separados (por ejemplo,
los archivos de licencia enlazados en la sección «Detalle», copiados desde el
tag indicado de cada librería) o incluirse íntegros en este archivo. Mientras
no estén incluidos aquí, este archivo es un inventario y no sustituye a esos
textos.

Todas las licencias listadas son permisivas y compatibles con la licencia MIT
de ChuspaPulse.