# Toolchain para compilar ChuspaPulse para Linux ARM64 (aarch64) desde x86_64.
#
# Paquetes necesarios (Ubuntu / Debian):
#   sudo apt install gcc-aarch64-linux-gnu g++-aarch64-linux-gnu
#
# Uso desde la raíz del repositorio:
#   cmake -S . -B build-aarch64 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64-linux.cmake
#   cmake --build build-aarch64
#
# Comprobar el binario generado:
#   file build-aarch64/<ejecutable>

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)

# Raíz del sysroot ARM64 instalado por los paquetes cross de Debian/Ubuntu
set(CMAKE_FIND_ROOT_PATH /usr/aarch64-linux-gnu)

# Los programas (herramientas de build) se buscan en la PC anfitriona;
# bibliotecas, cabeceras y paquetes solo en el sysroot ARM64
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
