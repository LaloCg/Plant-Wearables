# AgroFlow: Wearable Biosensor for Plant Phenotyping

**AgroFlow** es un dispositivo "wearable" no invasivo diseñado para el monitoreo fisiológico continuo de plantas. El sistema integra sensores ópticos y térmicos en un mecanismo flexible capaz de medir simultáneamente el **crecimiento del tallo** y la **velocidad del flujo de savia** en tiempo real.

**Desarrollado en:** Universidad Autónoma Chapingo  
**Materia:** Diseño de Sistemas Mecatrónicos  
**Plataforma:** ESP32 (Dual Core Processing)

---

## 🎯 Objetivo del Proyecto
Desarrollar una herramienta de fenotipado de bajo costo que permita a investigadores y agrónomos correlacionar el estrés hídrico con la micro-variación del diámetro del tallo, sin dañar los tejidos vegetales.



## ⚙️ Características Técnicas

### 1. Medición de Crecimiento (Dendrometría)
* **Sensor:** TCRT5000 (Óptico Reflexivo).
* **Método:** Codificación incremental lineal.
* **Resolución:** Detección de variaciones micrométricas mediante interrupciones de hardware (`attachInterrupt`).

### 2. Medición de Flujo de Savia
* **Método:** Granier / Heat Pulse (Balance de Energía).
* **Componentes:**
    * Calentador MOSFET controlado por PWM.
    * Termistores NTC (Aguas arriba / Aguas abajo).
* **Algoritmo:** Ecuación de Steinhart-Hart para precisión térmica y cálculo diferencial de temperatura ($\Delta T$).

### 3. Arquitectura de Software (Multitarea)
El firmware aprovecha los dos núcleos del **ESP32** para evitar bloqueos:
* **Core 0 (SaviaTask):** Ejecuta los cálculos matemáticos pesados, filtros de media móvil y control del calentador.
* **Core 1 (Main Loop):** Maneja las interrupciones críticas del encoder de crecimiento y la comunicación Serial de alta velocidad.

---

## 🔌 Configuración de Hardware

### Pinout (ESP32)
| Componente | Pin ESP32 | Función |
| :--- | :---: | :--- |
| **Sensor Crecimiento** | GPIO 25 | Entrada Digital (Interrupción) |
| **Calentador (MOSFET)** | GPIO 5 | Salida PWM |
| **NTC Arriba** | GPIO 34 | Entrada Analógica (ADC) |
| **NTC Abajo** | GPIO 35 | Entrada Analógica (ADC) |

---

## 💻 Visualización de Datos
El código está optimizado para visualizarse directamente en el **Arduino Serial Plotter**. Envía tramas formateadas para graficar 4 variables simultáneas:

1.  `Ref_Min` / `Ref_Max`: Límites estáticos para fijar la escala.
2.  `Crecimiento_mm`: Desplazamiento acumulado del tallo (Línea Azul).
3.  `Velocidad_Savia`: cm/h calculados por termometría (Línea Roja).

```cpp
// Ejemplo de trama de salida
Serial.print("Crecimiento_mm:");
Serial.print(global_crecimiento_mm);
Serial.print(",");
Serial.print("Velocidad_Savia:");
Serial.println(global_velocidad_savia);
