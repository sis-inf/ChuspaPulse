# Guía de internacionalización de mensajes CLI y alertas (ES/EN)



## 1. Objetivo



Establecer criterios para internacionalizar los mensajes visibles de ChuspaPulse en español e inglés, manteniendo la compatibilidad con los formatos de salida, las interfaces HTTP y las herramientas externas.



La internacionalización debe limitarse a los textos destinados a las personas. Los identificadores y contratos técnicos deben permanecer estables independientemente del idioma seleccionado.



## 2. Textos que deben traducirse



Se consideran traducibles los textos cuya finalidad es explicar información al usuario:



- Descripciones de las opciones mostradas por `--help`.

- Mensajes de error de los argumentos de línea de comandos.

- Mensajes descriptivos de alertas y recuperaciones.

- Mensajes informativos y explicaciones de errores mostrados en consola.



Los argumentos, valores y nombres técnicos incluidos dentro de estos mensajes deben conservarse.



## 3. Identificadores que nunca deben traducirse



| Elemento | Ejemplos | Regla |

|---|---|---|

| Opciones CLI | `--interval`, `--metrics`, `--once`, `--format`, `--config`, `--help` | Mantener exactamente |

| Métricas | `cpu`, `ram`, `disk`, `rx_bytes`, `tx_bytes` | Mantener exactamente |

| Formatos | `json`, `csv`, `prometheus`, `text` | Mantener exactamente |

| Claves JSON | `timestamp`, `metricas`, `nombre`, `valor`, `unidad`, `total`, `snapshots` | Mantener exactamente |

| Prometheus | Prefijo `chuspapulse_` y nombres normalizados | Mantener exactamente |

| Etiquetas técnicas | Nombres de etiquetas y valores estructurados | Mantener exactamente |

| HTTP | Códigos `200`, `400`, `500` | Mantener exactamente |

| Content-Type | `application/json`, `text/plain; version=0.0.4` | Mantener exactamente |

| Configuración | Claves TOML y nombres de variables de entorno | Mantener exactamente |



Los nombres de las métricas Prometheus se generan a partir del nombre interno de cada métrica. El prefijo `chuspapulse_` se conserva y los caracteres que no sean letras, números o guiones bajos se normalizan como guiones bajos.



Las claves JSON forman parte del contrato de intercambio de datos. Traducirlas podría romper clientes, scripts y herramientas que consumen la API.



Los valores descriptivos de errores enviados por HTTP pueden ser traducibles en una futura versión si se establece una negociación de idioma compatible. Hasta entonces deben conservarse estables.



## 4. Catálogo bilingüe de mensajes CLI



La siguiente tabla recoge mensajes existentes en `src/cli/arg_parser.cpp` y sus traducciones propuestas.



| Contexto | Español (ES) | Inglés (EN) |

|---|---|---|

| Ayuda | Uso: | Usage: |

| Ayuda | Opciones: | Options: |

| Intervalo | Intervalo de muestreo en milisegundos | Sampling interval in milliseconds |

| Métricas | Métricas a recolectar | Metrics to collect |

| Ejecución única | Ejecutar una sola lectura y salir | Perform a single reading and exit |

| Formato | Formato de salida con --once | Output format with --once |

| Ayuda | Mostrar ayuda | Show help |

| Versión | Mostrar versión | Show version |

| Error | Error: la lista de --metrics está vacía | Error: --metrics list is empty |

| Error | Error: métricas desconocidas | Error: unknown metrics |

| Error | Métricas válidas | Valid metrics |

| Error | Error: falta valor para --interval | Error: missing value for --interval |

| Error | --interval debe ser un entero positivo en milisegundos | --interval must be a positive integer in milliseconds |

| Error | --interval fuera de rango | --interval out of range |

| Error | Error: falta valor para --metrics | Error: missing value for --metrics |
| Error | Error: falta valor para --format | Error: missing value for --format |

| Error | Error: formato no soportado | Error: unsupported format |

| Error | Formatos válidos | Valid formats |

| Error | Error: falta ruta para --config | Error: missing path for --config |

| Error | Uso: --config <ruta> | Usage: --config <path> |

| Error | El archivo de configuración no existe | Configuration file does not exist |

| Error | No se puede leer el archivo de configuración | Cannot read configuration file |

| Error | Error: argumento desconocido | Error: unknown argument |



Los valores dinámicos, como rutas, nombres de argumentos, métricas y valores recibidos, deben insertarse sin traducirlos.



## 5. Catálogo bilingüe de mensajes de alertas



Los siguientes textos corresponden a `src/alertas/alerta_umbral.cpp` y `src/alertas/gestor_alertas.cpp`.



| Contexto | Español (ES) | Inglés (EN) |

|---|---|---|

| Alerta activa | Alerta: {metrica} {operador} {umbral} | Alert: {metric} {operator} {threshold} |

| Recuperación | Alerta resuelta: {metrica} {operador} {umbral} | Alert resolved: {metric} {operator} {threshold} |

| Error | Métrica desconocida | Unknown metric |

| Error | Métricas válidas | Valid metrics |

| Error | Operador no válido | Invalid operator |

| Error | Use '>' o '<'. | Use '>' or '<'. |

| Error | No se pudo guardar la alerta | Could not save the alert |



Los marcadores entre llaves representan valores dinámicos y no deben traducirse ni alterarse durante la sustitución.



Las métricas, operadores y umbrales deben conservar sus valores originales.



## 6. Consideraciones para mensajes HTTP e historial



La respuesta HTTP de alertas utiliza códigos como `200`, `400` y `500`, que deben permanecer invariantes.



La estructura JSON también debe conservar sus claves, por ejemplo `error`.



Actualmente, las alertas se envían mediante callbacks y sus mensajes se guardan en el historial SQLite. Por ello, no se recomienda traducir directamente el mensaje antes de almacenarlo.



Para evitar registros históricos con idiomas mezclados, se recomienda mantener un identificador estable del mensaje y sus parámetros, y aplicar la traducción al mostrarlo en una interfaz de usuario.



Hasta que exista un contrato de idioma para la API, los mensajes HTTP y los registros persistidos deben mantener su comportamiento actual.



## 7. Propuesta de implementación ligera en C++17



Se propone un catálogo de traducciones estático, compilado junto con el programa.



La solución puede utilizar:



- `enum class` para identificar los mensajes.

- `std::string_view` para almacenar referencias a textos constantes.

- Arreglos `constexpr` para mantener los catálogos ES y EN.

- Una función pequeña que seleccione el texto según el idioma activo.



No se recomienda incorporar bibliotecas externas de internacionalización para esta primera etapa, ya que el catálogo es pequeño y los mensajes están definidos en el propio proyecto.



### Ejemplo conceptual



```cpp

#include <string_view>



enum class Idioma {

       ES,

       EN

};



enum class Mensaje {

       Uso,

       Opciones,

       ErrorArgumentoDesconocido

};



constexpr std::string_view obtenerTexto(

       Mensaje mensaje,

       Idioma idioma

) {

       if (idioma == Idioma::EN) {

           switch (mensaje) {

               case Mensaje::Uso:

                   return "Usage:";

               case Mensaje::Opciones:

                   return "Options:";

               case Mensaje::ErrorArgumentoDesconocido:

                   return "Error: unknown argument";

           }

       }



       switch (mensaje) {

           case Mensaje::Uso:

               return "Uso:";

           case Mensaje::Opciones:

               return "Opciones:";

           case Mensaje::ErrorArgumentoDesconocido:

               return "Error: argumento desconocido";

       }



       return {};

}

```



Este ejemplo es ilustrativo y no representa una implementación actualmente integrada en ChuspaPulse.



### Selección del idioma



Se propone establecer una selección sencilla:



1. Un parámetro de idioma explícito, si se incorpora en el futuro.

2. Una variable de entorno, si se decide admitirla.

3. Español como idioma predeterminado para mantener el comportamiento actual.



La incorporación de una opción como `--lang es|en` debe considerarse una ampliación futura y no asumirse como funcionalidad existente.



## 8. Reglas para mantener la compatibilidad



1. No traducir nombres de opciones CLI.

2. No modificar nombres de métricas ni identificadores Prometheus.

3. No traducir claves JSON.

4. No modificar códigos HTTP ni tipos de contenido.

5. No traducir claves de configuración ni variables de entorno.

6. Mantener los valores dinámicos de los mensajes.

7. Evitar almacenar textos dependientes del idioma en el historial.

8. Mantener el español como idioma predeterminado durante la transición.

9. Agregar pruebas para comprobar que los identificadores técnicos no cambian entre idiomas.

10. Mantener el catálogo de mensajes centralizado para evitar textos duplicados.



## 9. Alcance



Esta guía define una propuesta de internacionalización para ChuspaPulse.



No implementa traducciones ni modifica el comportamiento del programa. La incorporación del catálogo y la selección del idioma deberán realizarse en una tarea de desarrollo independiente.
