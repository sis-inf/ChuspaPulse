\# Benchmarking competitivo de ChuspaPulse



\## 1. Objetivo



Este documento compara ChuspaPulse con cuatro herramientas de monitoreo de sistemas: Prometheus `node\_exporter`, Netdata, Telegraf y Glances.



El objetivo es identificar las diferencias de arquitectura, consumo de recursos, almacenamiento histórico, alertas, formatos de salida y compatibilidad multiplataforma. También se identifican los escenarios donde ChuspaPulse ofrece ventajas y las brechas técnicas que deben considerarse antes de utilizarlo en producción.



La comparación describe las características documentadas de cada herramienta. Los valores de consumo de recursos no deben interpretarse como resultados de una prueba de laboratorio homogénea, ya que dependen de la configuración, frecuencia de recolección, cantidad de métricas y carga del sistema.



\## 2. Herramientas evaluadas



| Herramienta | Lenguaje | Enfoque principal |

|---|---|---|

| ChuspaPulse | C++17 | Agente ligero con almacenamiento local y API HTTP |

| Prometheus node\_exporter | Go | Exportación de métricas de hardware y sistema para Prometheus |

| Netdata | C | Monitoreo y observabilidad en tiempo real con almacenamiento, dashboards y alertas |

| Telegraf | Go | Recolección, procesamiento y exportación de métricas mediante plugins |

| Glances | Python | Monitoreo multiplataforma mediante terminal, web y API |



\## 3. Comparación de arquitectura y dependencias



| Característica | ChuspaPulse | node\_exporter | Netdata | Telegraf | Glances |

|---|---|---|---|---|---|

| Lenguaje | C++17 | Go | C | Go | Python |

| Distribución | Ejecutable del agente | Binario estático | Agente instalable | Binario único | Paquete Python |

| Dependencias relevantes | SQLite3 y componentes HTTP | Sin dependencias externas en ejecución | Dependencias propias del agente | Sin dependencias externas en ejecución | Python y psutil |

| Arquitectura extensible | Collectors | Collectors | Integraciones y collectors | Plugins de entrada, salida, procesamiento y agregación | Plugins |

| Interfaz web integrada | No | No | Sí | No nativa | Sí, opcional |

| API | HTTP | HTTP para exposición de métricas | API y endpoints de integración | Según plugins y configuración | REST API |



ChuspaPulse utiliza C++17 y mantiene una arquitectura de agente con collectors, almacenamiento SQLite y servidor HTTP. Se distribuye como ejecutable, pero sus dependencias de SQLite3 y de los componentes HTTP pueden variar según la configuración de compilación y el tipo de enlace utilizado. Por ello, no debe considerarse automáticamente un binario completamente independiente de dependencias externas.



`node\_exporter` prioriza una distribución estática y una integración directa con Prometheus. Telegraf destaca por su arquitectura basada en plugins, mientras que Netdata integra capacidades de observabilidad más amplias. Glances ofrece una experiencia interactiva mediante terminal y servidor web, pero requiere el entorno de Python.



\## 4. Huella de recursos: CPU y RAM



\### 4.1. Datos documentados de ChuspaPulse



La documentación de rendimiento del proyecto establece las siguientes estimaciones:



| Métrica | Valor documentado |

|---|---|

| Memoria RSS en reposo | 15–25 MB |

| Memoria durante muestreo | 20–30 MB |

| Memoria máxima estimada | 40–50 MB |

| CPU en reposo | Menos de 0,1 % de un núcleo |

| CPU promedio | Menos de 0,5 % con intervalo de 10 segundos |

| CPU durante muestreo | 1–3 % durante aproximadamente 50–100 ms |

| Tamaño del binario | Aproximadamente 2–3 MB |



Estos valores corresponden a estimaciones documentadas por el proyecto y no constituyen una comparación experimental independiente frente a las otras herramientas.



\### 4.2. Referencia de Netdata



La documentación oficial de Netdata indica que una instalación típica de servidor utiliza aproximadamente 200 MB de RAM y menos del 5 % de un núcleo con la configuración predeterminada descrita por el proyecto.



Esta configuración incluye recolección por segundo de aproximadamente 3.000 métricas, alertas y otras funciones de observabilidad. En dispositivos de borde existen configuraciones más ligeras.



Por tanto, la cifra no representa un consumo mínimo universal ni debe compararse directamente con una configuración básica de ChuspaPulse.



\### 4.3. Comparación de disponibilidad de mediciones



| Herramienta | Información de recursos disponible en las fuentes consultadas |

|---|---|

| ChuspaPulse | Estimaciones documentadas de CPU y RAM |

| node\_exporter | Sin medición homogénea incluida en este documento |

| Netdata | Referencia oficial de consumo bajo una configuración específica |

| Telegraf | Sin medición homogénea incluida en este documento |

| Glances | Sin medición homogénea incluida en este documento |



No se asignan cifras de CPU o RAM a las herramientas para las que no se dispone de mediciones comparables.



\### 4.4. Metodología recomendada para una comparación experimental



Para obtener resultados reproducibles se recomienda:



1\. Utilizar el mismo equipo y sistema operativo.

2\. Mantener constantes la cantidad de CPU y memoria disponibles.

3\. Ejecutar cada agente por separado.

4\. Configurar intervalos de recolección equivalentes cuando sea posible.

5\. Medir memoria RSS y CPU durante un periodo de calentamiento y otro de observación.

6\. Registrar el número de métricas recolectadas y las funciones habilitadas.

7\. Repetir las mediciones y calcular promedios.

8\. Registrar el tamaño del almacenamiento generado y el tráfico de red.



En ChuspaPulse se puede utilizar el subcomando `bench` para medir el tiempo de ejecución de los collectors:



```bash

./ChuspaPulse bench --iteraciones 100

```



Este comando mide el tiempo de ejecución de los collectors; no sustituye una medición del consumo total de CPU y RAM del proceso.



\## 5. Almacenamiento histórico



| Característica | ChuspaPulse | node\_exporter | Netdata | Telegraf | Glances |

|---|---|---|---|---|---|

| Almacenamiento histórico integrado | Sí | No | Sí | Depende de la configuración y destino | Depende de la configuración de exportación |

| Motor local | SQLite | No aplica | Base de datos propia | No tiene una base histórica general integrada | No es su función principal |

| Retención | Configurable en el proyecto | Depende de Prometheus u otro consumidor | Configurable por tiers | Depende del destino | Depende del destino |

| Replicación distribuida | No | No | Arquitectura distribuida mediante Parents | Depende de los destinos | Depende de los destinos |



Una ventaja de ChuspaPulse es que SQLite permite guardar snapshots históricos localmente sin desplegar una base de datos de series temporales independiente.



Esta decisión simplifica instalaciones pequeñas y entornos donde se necesita consultar el historial desde el propio agente.



Sin embargo, SQLite no proporciona replicación ni alta disponibilidad multi-host. No debe utilizarse el mismo archivo de base de datos como almacenamiento compartido entre varios hosts.



Netdata ofrece una base de datos local propia con diferentes modos de almacenamiento y retención. `node\_exporter` expone métricas para que Prometheus u otro consumidor se encargue de almacenarlas. Telegraf permite enviar datos a múltiples destinos mediante plugins.



\## 6. Alertas locales



| Característica | ChuspaPulse | node\_exporter | Netdata | Telegraf | Glances |

|---|---|---|---|---|---|

| Evaluación local de reglas | Sí | No nativa | Sí | Depende de plugins y configuración externa | Sí |

| Umbrales | Sí | No nativo | Sí | Según integración | Sí |

| Historial de alertas | SQLite | No | Sí, según configuración | Depende del destino | Eventos según configuración |

| Notificaciones avanzadas | No integradas | No | Sí | Mediante integraciones | Limitadas frente a plataformas dedicadas |



ChuspaPulse incorpora un módulo de alertas que evalúa reglas sobre métricas del sistema.



Las reglas actuales permiten evaluar CPU, RAM, disco y tráfico de red mediante operadores de comparación. Cuando una regla cambia de estado, el agente ejecuta un callback y registra la activación en el historial SQLite cuando el almacenamiento está configurado.



Las alertas actuales tienen limitaciones:



\- Se activan en la primera lectura que cumple la condición.

\- No exigen varias lecturas consecutivas.

\- No aplican histéresis.

\- No incorporan un sistema completo de notificaciones externas.



Netdata ofrece un sistema de alertas más avanzado, con plantillas, capacidades de alertas y notificaciones más completas y acciones de notificación. `node_exporter` se limita a exponer métricas y normalmente se combina con Prometheus y Alertmanager para gestionar alertas.



\## 7. Formatos de salida e integración



ChuspaPulse documenta los siguientes formatos:



\- JSON.

\- CSV.

\- Texto.

\- Prometheus.

\- OpenMetrics.

\- Influx.

\- YAML.

\- Markdown.



Como formatos especialmente relevantes para interoperabilidad, destacan JSON, CSV, Prometheus y OpenMetrics.



| Herramienta | Formatos e integración |

|---|---|

| ChuspaPulse | JSON, CSV, texto, Prometheus, OpenMetrics, Influx, YAML y Markdown |

| node\_exporter | Exposición de métricas en formato Prometheus |

| Netdata | API y exportación mediante integraciones, incluyendo Prometheus |

| Telegraf | Serializadores y plugins para distintos destinos y formatos |

| Glances | Exportación a CSV, JSON, InfluxDB y otros destinos |



ChuspaPulse ofrece flexibilidad para consultar métricas desde scripts, aplicaciones, herramientas compatibles con Prometheus y procesos de análisis de datos.



Telegraf destaca por la amplitud de sus plugins de salida y la posibilidad de combinar diferentes destinos. Glances también proporciona múltiples opciones de exportación.



\## 8. Compatibilidad multiplataforma



| Sistema operativo | ChuspaPulse | node\_exporter | Netdata | Telegraf | Glances |

|---|---|---|---|---|---|

| Linux | Sí | Sí | Sí | Sí | Sí |

| Windows | Sí, Windows 10/11 | Se recomienda Windows Exporter | Sí | Sí | Sí |

| macOS | No | Soporte según collectors | Sí | Sí | Sí |

| FreeBSD | No documentado como soportado | Soporte según collectors | Sí | Sí | Según versión y dependencias |



ChuspaPulse dispone de collectors específicos para Linux y Windows. Sin embargo, no debe asumirse una equivalencia completa entre ambas plataformas: algunas métricas, como load average, tienen semánticas diferentes.



El soporte para macOS no está implementado actualmente. Tampoco debe afirmarse que existe paridad funcional completa de todas las métricas entre Linux y Windows.



`node\_exporter` está orientado a sistemas Unix; su documentación recomienda Windows Exporter para entornos Windows. Telegraf y Glances ofrecen una cobertura multiplataforma más amplia.



\## 9. Diferenciadores de ChuspaPulse



Los principales diferenciadores del proyecto son:



\### 9.1. Implementación en C++17



El uso de C++17 permite desarrollar un agente nativo con control sobre la memoria y los recursos utilizados. La distribución como ejecutable facilita su despliegue en entornos donde se desea evitar un runtime de Python o una plataforma de observabilidad completa.



\### 9.2. SQLite local integrado



El almacenamiento histórico SQLite permite conservar snapshots en el mismo host sin requerir un servidor de base de datos externo.



\### 9.3. Varios formatos de salida



La disponibilidad de formatos estructurados y de monitoreo facilita la integración con scripts, aplicaciones y herramientas externas.



\### 9.4. Alertas locales



El agente puede evaluar umbrales y almacenar las activaciones localmente sin necesitar un stack externo de evaluación de reglas para los casos básicos.



\### 9.5. Simplicidad operativa



ChuspaPulse busca cubrir necesidades de monitoreo de sistema con una instalación y configuración relativamente sencillas.



\## 10. Brechas técnicas y oportunidades de mejora



Las ventajas anteriores no eliminan las siguientes limitaciones:



| Brecha | Estado actual | Impacto |

|---|---|---|

| TLS integrado | No implementado | El servidor HTTP no cifra el tráfico por sí mismo |

| Autenticación HTTP | No implementada como capacidad completa | No debe exponerse la API directamente a redes no confiables |

| Paridad completa en Windows | Limitada | Algunas métricas pueden diferir entre sistemas operativos |

| macOS | No soportado | No es apropiado para despliegues en esa plataforma |

| eBPF | No documentado como capacidad implementada | No dispone de instrumentación eBPF para observabilidad avanzada del kernel |

| Almacenamiento distribuido | No implementado | SQLite está orientado al almacenamiento local |

| Alertas avanzadas | Limitadas | No cuenta con todas las capacidades de reglas, notificaciones e histéresis de plataformas maduras |



Mientras TLS no esté implementado, se recomienda utilizar un proxy reverso para terminar TLS y evitar exponer directamente el servidor HTTP a redes no confiables.



Las brechas de seguridad, compatibilidad y observabilidad avanzada deben considerarse al evaluar su uso en producción.



\## 11. Escenarios de uso recomendados



\### Elegir ChuspaPulse cuando:



\- Se necesita un agente de monitoreo sencillo.

\- Se desea almacenar un historial local mediante SQLite.

\- Se requieren alertas básicas sin desplegar un sistema externo.

\- Se necesitan formatos de salida variados.

\- El entorno utiliza Linux o Windows dentro de las capacidades implementadas.

\- Se prioriza una instalación compacta y una configuración directa.



\### Elegir node\_exporter cuando:



\- La infraestructura ya utiliza Prometheus.

\- Se necesita un exportador especializado para métricas de sistemas Unix.

\- Se desea aprovechar el ecosistema de collectors y herramientas de Prometheus.



\### Elegir Netdata cuando:



\- Se necesita un dashboard web integrado.

\- Se requiere observabilidad en tiempo real.

\- Se necesitan alertas avanzadas y análisis de anomalías.

\- Se desea monitorear sistemas, aplicaciones, redes y otros componentes desde una misma plataforma.



\### Elegir Telegraf cuando:



\- Se necesita recolectar métricas de numerosas fuentes.

\- Se requiere transformar y agregar datos.

\- Se necesitan múltiples destinos de exportación.

\- La infraestructura depende de un ecosistema amplio de plugins.



\### Elegir Glances cuando:



\- Se necesita una herramienta interactiva para inspeccionar un sistema.

\- Se desea una interfaz de terminal o web.

\- Se necesita una API para consultar métricas y exportar información.



\## 12. Conclusión



ChuspaPulse se posiciona como un agente de monitoreo ligero orientado a instalaciones sencillas, con almacenamiento histórico SQLite, formatos de salida variados y evaluación local de alertas.



Su principal ventaja no es reemplazar todas las capacidades de plataformas maduras, sino ofrecer un conjunto compacto de funciones para escenarios donde la simplicidad operativa y el almacenamiento local son prioritarios.



Netdata, Telegraf, `node\_exporter` y Glances resuelven necesidades diferentes y cuentan con ecosistemas y capacidades que ChuspaPulse todavía no implementa.



Antes de utilizar ChuspaPulse en infraestructuras críticas o distribuidas, deben considerarse sus brechas en TLS, autenticación HTTP, compatibilidad completa entre plataformas, eBPF y almacenamiento distribuido.



\## 13. Referencias



\### Documentación de ChuspaPulse



\- \[Rendimiento y requisitos de hardware](../rendimiento.md).

\- \[Benchmark de collectors](../bench.md).

\- \[Comparación de herramientas](../comparacion-herramientas.md).

\- \[Comparativa de plataformas](../comparativa-plataformas.md).

\- \[Comparación de formatos de salida](../exportacion-formatos.md).

\- \[Guía de alertas](../alertas.md).

\- \[Configuración HTTPS/TLS](../seguridad-tls.md).

\- \[Limitaciones conocidas](../limites-conocidos.md).



\### Documentación oficial externa



\- \[Prometheus node\_exporter](https://github.com/prometheus/node\_exporter).

\- \[Guía oficial de Prometheus Node Exporter](https://prometheus.io/docs/guides/node-exporter/).

\- \[Netdata: Resource utilization](https://learn.netdata.cloud/docs/netdata-agent/resource-utilization/).

\- \[Netdata: Database](https://learn.netdata.cloud/docs/netdata-agent/database).

\- \[Netdata: Alerts and Notifications](https://learn.netdata.cloud/docs/alerts-%26-notifications/).

\- \[Telegraf Documentation](https://docs.influxdata.com/telegraf/v1/).

\- \[Telegraf Plugin Directory](https://docs.influxdata.com/telegraf/v1/plugins/).

\- \[Glances Documentation](https://glances.readthedocs.io/en/latest/).

\- \[Glances Installation](https://glances.readthedocs.io/en/latest/install.html).



\---



\*\*Nota metodológica:\*\* las características y estimaciones de ChuspaPulse se basan en la documentación existente del proyecto. Las características de herramientas externas se basan en su documentación oficial. No se presentan cifras de consumo como resultados comparativos de laboratorio cuando no se dispone de mediciones realizadas bajo condiciones equivalentes.
