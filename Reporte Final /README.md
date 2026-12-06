# M.I.L.A.G.R.O. 🤖💓
### Monitor Inteligente de Latidos, Actitud, Giros y Reposo OLED

<p align="center">
  **Sistema inteligente de monitoreo de ritmo cardíaco y postura mediante sensores y procesamiento embebido.**
</p>

---

## 📌 Descripción del proyecto

**M.I.L.A.G.R.O.** (Monitor Inteligente de Latidos, Actitud, Giros y Reposo OLED) es un prototipo de dispositivo wearable desarrollado con el propósito de monitorear parámetros fisiológicos y posturales del usuario en tiempo real.

El proyecto surge como respuesta a los problemas de estrés, fatiga y mala postura asociados con la sobrecarga académica, especialmente en estudiantes.

Mediante la integración de sensores biométricos, una unidad de procesamiento STM32 y una pantalla OLED, el sistema permite visualizar información relacionada con el ritmo cardíaco, la postura corporal y una representación del estado de ánimo basada en parámetros fisiológicos.

El procesamiento se realiza localmente en un microcontrolador, utilizando técnicas de procesamiento digital de señales y un sistema operativo de tiempo real (FreeRTOS).

## 🎯 Objetivos

- Monitorear el ritmo cardíaco mediante fotopletismografía (PPG).
- Detectar y medir desviaciones de postura mediante una unidad de medición inercial (IMU).
- Procesar las señales biométricas en tiempo real.
- Visualizar BPM, postura, hora y estado del sistema mediante una pantalla OLED.
- Implementar una interfaz de monitoreo complementaria en Python.
- Integrar adquisición de datos mediante DMA y tareas concurrentes con FreeRTOS.

## ⚙️ Arquitectura del sistema

El funcionamiento general del sistema se divide en cuatro etapas:

1. **Medición:** adquisición de la señal PPG y datos del acelerómetro.
2. **Procesamiento:** filtrado digital y detección de latidos mediante el STM32F411.
3. **Decisión:** clasificación de postura y asignación de bandas de BPM.
4. **Visualización:** presentación de resultados en una pantalla OLED y un dashboard en computadora.

## 🔌 Hardware utilizado

| Componente | Función |
|---|---|
| STM32F411CEU6 Black Pill V3.0 | Unidad principal de procesamiento |
| XD-58D | Sensor de pulso mediante fotopletismografía |
| BMI270 | Sensor inercial para medición de postura |
| OLED 128x64 SSD1306 | Interfaz visual del dispositivo |
| RTC DS3231 | Respaldo externo para el reloj |
| ST-Link V2 | Programación y depuración mediante SWD |

### Especificaciones principales

- Microcontrolador ARM Cortex-M4F a 100 MHz.
- ADC de 12 bits.
- Adquisición PPG a 250 Hz.
- Adquisición del acelerómetro a 25 Hz.
- Comunicación I2C para sensores y pantalla.
- Pantalla OLED con actualización a 25 Hz.
- Comunicación de depuración mediante SWD.

## 💻 Software y tecnologías

- **Lenguaje C:** programación del firmware embebido.
- **STM32 HAL:** interacción con los periféricos del microcontrolador.
- **FreeRTOS:** administración de tareas y ejecución concurrente.
- **DMA:** transferencia de datos del ADC sin intervención constante del CPU.
- **Python:** procesamiento complementario y visualización.
- **Streamlit:** desarrollo del dashboard de monitoreo.
- **KiCad:** diseño del esquemático y PCB.

## 📊 Procesamiento digital de señales

Para obtener una señal PPG adecuada, se implementó un filtro pasa-banda Butterworth de segundo orden, compuesto por:

- **Filtro pasa-altas:** frecuencia de corte de 0.65 Hz, para eliminar el componente DC y las variaciones lentas.
- **Filtro pasa-bajas:** frecuencia de corte de 4.6 Hz, para reducir ruido de alta frecuencia.

La implementación se realiza en lenguaje C mediante la estructura de forma directa II transpuesta y operaciones en punto flotante.

### Detección de latidos

El sistema utiliza un algoritmo de detección de picos sobre la señal filtrada para calcular los intervalos entre latidos (IBI).

A partir de estos intervalos se obtiene la frecuencia cardíaca en BPM:

\[
BPM = \frac{60 \cdot 250}{IBI_{\text{promedio}}}
\]

Donde el intervalo promedio se expresa en muestras, considerando una frecuencia de muestreo de 250 Hz.

También se implementa una detección automática de contacto con el dedo para evitar realizar mediciones cuando el sensor no está en contacto con la piel.

## 🧍 Medición de postura

El sensor BMI270 permite obtener información de aceleración en tres ejes.

El sistema utiliza el acelerómetro para calcular los ángulos de inclinación respecto a la gravedad y establecer una postura de referencia personalizada.

Características principales:

- Lectura del acelerómetro a 25 Hz.
- Rango de medición configurado en ±2g.
- Promedio de cuatro muestras.
- Calibración inicial mediante 15 lecturas.
- Umbral de desviación postural de 22°.
- Confirmación del cambio de postura después de tres lecturas consecutivas.

## 🧠 Clasificación del estado de ánimo

El prototipo utiliza bandas de frecuencia cardíaca para representar diferentes estados mediante expresiones visuales en la pantalla OLED.

| Clasificación | Frecuencia cardíaca |
|---|---|
| Bajo | Menos de 65 BPM |
| Normal | 65–94 BPM |
| Alto | 95 BPM o más |

La representación visual se complementa con la información postural:

- **Alto:** expresión asociada con estrés o enojo.
- **Normal:** expresión feliz o triste dependiendo de la postura.
- **Bajo:** expresión triste.

Esta clasificación es una representación experimental del prototipo y no constituye una evaluación psicológica ni un diagnóstico médico.

## ⏱️ Arquitectura de tiempo real (FreeRTOS)

El firmware utiliza dos tareas principales para organizar el procesamiento:

| Tarea | Prioridad | Función |
|---|---|---|
| Task_DSP | Alta | Filtrado PPG, detección de latidos y cálculo de BPM |
| Task_OLED | BelowNormal | Lectura del BMI270, cálculo de postura y actualización de pantalla |

El ADC es activado mediante TIM2 a 250 Hz y utiliza DMA con un búfer circular de 128 muestras.

Cada 64 muestras se genera una notificación que activa la tarea de procesamiento digital de señales.

Esta arquitectura permite optimizar el uso del procesador y mantener una adquisición de datos determinista.

## 🖥️ Interfaz de usuario

La pantalla OLED presenta:

- Hora actual.
- Frecuencia cardíaca en BPM.
- Estado de la postura.
- Estado de contacto del sensor.
- Onda de la señal PPG.
- Representación gráfica del estado de ánimo.

Adicionalmente, se desarrolló un dashboard en Python utilizando Streamlit para complementar la visualización y el análisis de los datos adquiridos mediante comunicación ST-Link/SWD.

## 📈 Alcance del prototipo

### Funcionalidades implementadas

- [x] Adquisición de señal PPG a 250 Hz.
- [x] Filtrado digital de la señal.
- [x] Detección de latidos y cálculo de BPM.
- [x] Adquisición de intervalos IBI.
- [x] Detección de contacto con el dedo.
- [x] Medición de postura mediante BMI270.
- [x] Calibración de postura de referencia.
- [x] Visualización en pantalla OLED.
- [x] Implementación de FreeRTOS con DMA y dos tareas.
- [x] Comunicación SWD mediante ST-Link.
- [x] Dashboard en Python y Streamlit.
- [x] Registro del estado de ánimo.
- [x] Diseño de PCB en KiCad.

### Trabajo futuro

- [ ] Integración de la PCB ensamblada.
- [ ] Implementación de alimentación mediante batería LiPo.
- [ ] Comunicación inalámbrica Bluetooth Low Energy (BLE).
- [ ] Fusión de datos del acelerómetro y giroscopio.
- [ ] Mejora de la detección de contacto.
- [ ] Validación de BPM y variabilidad del pulso.
- [ ] Almacenamiento permanente del historial.
- [ ] Investigación de la relación entre biometría y estado emocional.

## 👩‍💻 Equipo de desarrollo

Proyecto desarrollado en el Tecnológico de Monterrey.

- Ana Chávez
- Vanessa Salazar
- Ángeles Araiza

## 📚 Contexto académico

**Institución:** Tecnológico de Monterrey  
**Proyecto:** M.I.L.A.G.R.O.  
**Fecha de presentación:** 2 de diciembre de 2025.

---

**M.I.L.A.G.R.O. — Tecnología, biometría e ingeniería al servicio del bienestar.**

> Nota: Este proyecto es un prototipo académico y experimental. Las mediciones y clasificaciones presentadas no sustituyen dispositivos médicos ni evaluaciones profesionales.
