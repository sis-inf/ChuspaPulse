# Auto-monitoreo del Agente

> ⚠️ **Función prevista; no implementada.** Las métricas de auto-monitoreo descritas aquí no existen en la versión actual de ChuspaPulse: el agente no las calcula ni las expone. Este documento describe el diseño previsto. Estado: [roadmap](roadmap.md#funciones-previstas-no-implementadas).

## Descripción

Además de recopilar métricas del sistema monitoreado, **ChuspaPulse** realizaría un seguimiento de su propio estado de funcionamiento mediante un conjunto de métricas de auto-monitoreo.

Estas métricas permitirían verificar que el agente se ejecuta correctamente, identificar consumos excesivos de recursos y detectar degradaciones de rendimiento antes de que afecten la recolección de información.

Es importante destacar que estas métricas describirían el comportamiento del propio agente **ChuspaPulse**, no del equipo o sistema que está siendo monitoreado.

---

# Métricas previstas

## `chuspapulse.self_memory_bytes`

### Descripción

Indicaría la cantidad de memoria utilizada por el proceso de ChuspaPulse.

### Unidad

Bytes.

### Propósito

Permitiría detectar incrementos anormales en el consumo de memoria, como posibles fugas (memory leaks) o un crecimiento inesperado durante la ejecución prolongada del agente.

### Interpretación

* Valores estables indicarían un consumo de memoria normal.
* Un crecimiento continuo podría requerir una revisión del comportamiento del agente.

---

## `chuspapulse.self_cpu_pct`

### Descripción

Representaría el porcentaje de uso de CPU correspondiente únicamente al proceso de ChuspaPulse.

### Unidad

Porcentaje (%).

### Propósito

Permitiría verificar que el agente no consuma una cantidad excesiva de recursos del procesador mientras realiza las tareas de monitoreo.

### Interpretación

* Un uso bajo sería el comportamiento esperado.
* Un incremento sostenido podría indicar ciclos de trabajo demasiado frecuentes o procesamiento excesivo.

---

## `chuspapulse.collector_duration_ms`

### Descripción

Mediría el tiempo necesario para ejecutar un collector individual.

### Unidad

Milisegundos (ms).

### Propósito

Permitiría identificar collectors cuyo tiempo de ejecución es superior al esperado.

### Interpretación

* Duraciones bajas indicarían una ejecución eficiente.
* Duraciones elevadas podrían señalar operaciones costosas o bloqueos durante la recolección de datos.

---

## `chuspapulse.ciclo_duration_ms`

### Descripción

Indicaría el tiempo total requerido para completar un ciclo completo de recolección de métricas.

### Unidad

Milisegundos (ms).

### Propósito

Permitiría conocer el rendimiento global del proceso de monitoreo y verificar si el tiempo de ejecución del ciclo permanece dentro de los límites esperados.

### Interpretación

* Un tiempo estable facilitaría mantener una frecuencia constante de monitoreo.
* Un incremento progresivo podría afectar la periodicidad de la recolección.

---

# Importancia del auto-monitoreo

Las métricas de auto-monitoreo ayudarían a evaluar la salud del propio agente ChuspaPulse.

Gracias a ellas sería posible detectar situaciones como:

* Consumo excesivo de memoria.
* Uso elevado de CPU.
* Collectors con tiempos de ejecución elevados.
* Ciclos completos de monitoreo demasiado lentos.

Esta información permitiría identificar problemas del agente antes de que afecten la calidad de las métricas recolectadas.

---

# Diferencia respecto a las métricas del sistema

Las métricas de auto-monitoreo no describirían el estado del sistema monitoreado.

Su objetivo sería medir exclusivamente el comportamiento interno del proceso **ChuspaPulse**, permitiendo supervisar el rendimiento y la estabilidad del agente encargado de recopilar las métricas.