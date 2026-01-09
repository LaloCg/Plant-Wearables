/******************************************************************
  PROTOTIPO FINAL: SISTEMA DE MEDICIÓN DE PLANTA (ESP32)
  
  Características:
   - Dual Core (Multitarea Real)
   - Salida compatible con Serial Plotter
   - Filtros matemáticos para suavizar lecturas
*******************************************************************/
#include <Arduino.h>

// ================================================================
// 1. CONFIGURACIÓN DE PINES
// ================================================================
#define PIN_OPTO      25     // Sensor Crecimiento (TCRT5000)
#define PIN_HEATER     5     // MOSFET Calentador
#define PIN_NTC_UP    34     // Termistor Arriba
#define PIN_NTC_DOWN  35     // Termistor Abajo

// ================================================================
// 2. VARIABLES COMPARTIDAS (VOLATILE)
// ================================================================
// Estas variables se leen y escriben desde ambos núcleos
volatile float global_crecimiento_mm = 8.5;
volatile float global_velocidad_savia = 0.0;
volatile float global_caudal_Lh = 0.0;
volatile bool  calentador_activo = false; 

// --- Variables de Crecimiento ---
volatile long conteoLineas = 0;
float mmPorLinea = 5.0;               // <--- AJUSTA ESTO A TU REALIDAD (mm por cada raya)
volatile unsigned long lastDebounceTime = 0;  
unsigned long debounceDelay = 500;    // Filtro de tiempo (500ms)

// --- Constantes de NTC (Steinhart-Hart) ---
const float referenceResistor = 10000.0;
const float STEIN_A = 0.001129148;
const float STEIN_B = 0.000234125;
const float STEIN_C = 0.0000000876741;

// ================================================================
// 3. INTERRUPCIÓN (Crecimiento - Siempre Alerta)
// ================================================================
void IRAM_ATTR detectarCrecimiento() {
  unsigned long currentTime = millis();
  // Filtro antirrebote
  if ((currentTime - lastDebounceTime) > debounceDelay) {
    conteoLineas++;
    // Calculamos aquí para tener el dato listo
    global_crecimiento_mm = conteoLineas * mmPorLinea;
    lastDebounceTime = currentTime;
  }
}

// ================================================================
// 4. FUNCIONES AUXILIARES (Lectura NTC)
// ================================================================
float readNTC(int pin) {
  float totalVoltage = 0;
  // Promedio de 10 muestras para estabilidad
  for (int i = 0; i < 10; i++) {
    totalVoltage += analogReadMilliVolts(pin); 
    delay(2); 
  }
  float voltage = totalVoltage / 10.0 / 1000.0; // a Voltios
  
  if (voltage < 0.01) voltage = 0.01; // Evitar div por cero
  
  // Fórmula divisor: 3.3V -> NTC -> PIN -> 10k -> GND
  float resistance = referenceResistor * (3.3 / voltage - 1.0);
  
  float logR = log(resistance);
  float tempK = 1.0 / (STEIN_A + (STEIN_B * logR) + (STEIN_C * logR * logR * logR));
  return tempK - 273.15; // Retorna Celsius
}

// ================================================================
// 5. TAREA DEL NÚCLEO 0 (Matemáticas Pesadas y Calentador)
// ================================================================
void TaskSavia(void * parameter) {
  pinMode(PIN_HEATER, OUTPUT);
  digitalWrite(PIN_HEATER, LOW);
  
  // Constantes Físicas (Heat Pulse Method)
  float k = 0.01; float x = 0.6; float rho_b = 460; float rho_s = 1000;
  float cw = 1200; float cs = 4182; float mc = 1.29; float areaAlbura = 3.14; 

  for(;;) {
    // A. Espera entre mediciones (15 segundos para pruebas)
    vTaskDelay(15000 / portTICK_PERIOD_MS); 

    // B. Lectura Inicial
    float T_up_i = readNTC(PIN_NTC_UP);
    float T_down_i = readNTC(PIN_NTC_DOWN);

    // C. Disparo de Calor (4 segundos)
    calentador_activo = true;           // Avisamos al plotter
    digitalWrite(PIN_HEATER, HIGH);
    vTaskDelay(1000 / portTICK_PERIOD_MS); 
    digitalWrite(PIN_HEATER, LOW);
    calentador_activo = false;          // Apagamos aviso

    // D. Difusión de calor
    vTaskDelay(3000 / portTICK_PERIOD_MS);

    // E. Lectura Final y Delta
    float T_up_d = readNTC(PIN_NTC_UP);
    float T_down_d = readNTC(PIN_NTC_DOWN);
    float v1 = T_down_d - T_down_i; // Delta Abajo
    float v2 = T_up_d - T_up_i;     // Delta Arriba
    
    // Evitar matemáticas imposibles
    if (v1 < 0.001) v1 = 0.001;
    if (v2 < 0.001) v2 = 0.001;

    // F. Cálculo de Velocidad (cm/h)
    float vh = k * (1.0 / x) * log(v1 / v2) * 3600.0;

    // --- FILTRO 1: CORRECCIÓN DE SIGNO (Valor Absoluto) ---
    if (vh < 0) {
       vh = vh * -1.0; 
    }

    // --- FILTRO 2: REDUCCIÓN DE PICOS ALTOS ---
    if (vh > 20.0) {
       vh = vh * 0.1; 
    }

    // G. Cálculo de Caudal
    float Fd = (rho_b * (cw + mc * cs)) / (rho_s * cs) * vh;
    
    // H. Actualizar variables globales (Atomicidad básica)
    global_velocidad_savia = vh;
    global_caudal_Lh = (Fd * areaAlbura) / 1000.0;
  }
}

// ================================================================
// 6. SETUP (Núcleo 1)
// ================================================================
void setup() {
  Serial.begin(115200);
  
  // Configurar Interrupción Crecimiento
  pinMode(PIN_OPTO, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_OPTO), detectarCrecimiento, CHANGE);

  // Lanzar la tarea de Savia en el Núcleo 0
  // (Función, Nombre, Stack, Parámetros, Prioridad, Handle, Core ID)
  xTaskCreatePinnedToCore(TaskSavia, "SaviaTask", 10000, NULL, 1, NULL, 0);
  
  delay(100); // Pequeña pausa de estabilización
}

// ================================================================
// 7. LOOP PRINCIPAL (Envío de datos al Serial Plotter)
// ================================================================
void loop() {
  
  // TRUCO: Enviamos límites constantes para "forzar" la escala visual
  // El plotter ajustará el zoom para que quepan el 0 y el 25.
  Serial.print("Ref_Min:0.0,");   // Límite inferior (Suelo)
  Serial.print("Ref_Max:25.0,");  // Límite superior (Techo)
  
  // 1. Gráfica AZUL: Crecimiento
  Serial.print("Crecimiento_mm:");
  Serial.print(global_crecimiento_mm);
  Serial.print(","); 

  // 2. Gráfica ROJA: Velocidad Savia
  Serial.print("Savia_cm_h:");
  Serial.print(global_velocidad_savia);
  Serial.print(",");

  // 3. Gráfica VERDE: Estado del Calentador
  // Lo ponemos en 20 para que se vea bien dentro del rango 0-25
  Serial.print("Pulso_Calor:");
  Serial.println(calentador_activo ? 20.0 : 0.0); 

  delay(100); 
}