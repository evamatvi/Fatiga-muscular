#include <Arduino.h>
#include <SPI.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include "ble.h"
#include "processing.h"
#include "shared_types.h"

// Configuracio pins ESP32 i parametres generals del sistema.
constexpr int CS_PIN = 5; 
constexpr int GPIO_RED = 25;
constexpr int GPIO_IR = 26;
constexpr int ADC_DRDY_PIN = 19;
constexpr int SPI_SCLK_PIN = 18;
constexpr int SPI_MISO_PIN = 19;
constexpr int SPI_MOSI_PIN = 23;

constexpr uint8_t RED_DAC_LEVEL = 62;
constexpr uint8_t IR_DAC_LEVEL = 30;
constexpr uint32_t SERIAL_LOG_INTERVAL_MS = 1000;
constexpr uint32_t SMO2_MUTEX_TIMEOUT_MS = 5;
constexpr float MIN_USABLE_NET_SIGNAL_V = 0.005f;
constexpr float MAX_USABLE_NET_SIGNAL_V = 1.20f;

//Nuclis i prioritats de les tasques FreeRTOS
constexpr uint8_t ACQUISITION_CORE = 1;
constexpr uint8_t PROCESSING_CORE = 0;
constexpr uint8_t BLE_CORE = 0;
constexpr UBaseType_t ACQUISITION_PRIORITY = 3;
constexpr UBaseType_t PROCESSING_PRIORITY = 2;
constexpr UBaseType_t BLE_PRIORITY = 1;
constexpr uint16_t OPTICAL_QUEUE_LENGTH = 10; //cua per frames òptics, pot acumular uns quants en cas de processament lent
constexpr uint32_t PROCESSING_INTERVAL_MS = 500; //durada de la finestra d'acumulació de mostres abans de calcular SmO2

// Adreces de registres de l'ADC 
constexpr uint8_t REG_ADCMODE = 0x01; //registre de control del mode de conversió
constexpr uint8_t REG_DATA = 0x04; //registre on es llegeix el resultat de la conversió
constexpr uint8_t REG_ID = 0x07; //registre identificació del ADC
constexpr uint8_t REG_CH0 = 0x10; //registre de configuració del canal 0
constexpr uint8_t REG_SETUP0 = 0x20; //registre de configuració del setup 0
constexpr uint8_t REG_FILT0 = 0x28; //registre de configuració del filtre 0
constexpr int ADC_SETTLE_SAMPLES_AFTER_PHASE_CHANGE = 2; //mostres a descartar després del canvi de fase

SPISettings g_spiSettings(1000000, MSBFIRST, SPI_MODE3); //configuració SPI amb que es comunica amb l'ADC

QueueHandle_t g_opticalFrameQueue = nullptr; //cua trames entre adquisició i processament
SemaphoreHandle_t g_smO2Mutex = nullptr; //mutex per protegir l'accés a g_latestSmO2
SemaphoreHandle_t g_adcDataReadySemaphore = nullptr; //semafor que sincronitza la tasca d'adquisicio amb l'interrupt de DRDY

TaskHandle_t g_taskBleHandle = nullptr; //handle tasca BLE

MovingAverageFilter g_redFilter = {}; //filtre mitjana canal RED
MovingAverageFilter g_irFilter = {}; //filtre mitjana canal IR
SmO2Result g_latestSmO2 = {}; //resultat més recent de SmO2
SmO2BaselineState g_smo2Baseline = {}; //smo2 baseline
AcquisitionPhase g_acquisitionPhase = AcquisitionPhase::RedOn; //fase actual del cicle d'adquisició
OpticalFrame g_currentFrame = {}; //frame òptic actual

bool g_adcReady = false; //indica si l'adc està preparat per convertir
bool g_holdCsLowForDrdy = false; //mantenir CS baix durant DRDY 
bool g_adcInterruptAttached = false; //indica si la interrupció de DRDY està activa
volatile bool g_drdyInterruptFlag = false; //s'activa quan arriba la interrupció de DRDY
int g_samplesToDiscard = 0; //mostres descartades després de cada canvi de fase

void forceLedOff(int gpioPin) {
  //Pre: gpioPin és un pin vàlid connectat a un LED
  //Post: el LED connectat a gpioPin queda forçat a estat apagat
  dacWrite(gpioPin, 0);
  dacDisable(gpioPin);
  pinMode(gpioPin, OUTPUT);
  digitalWrite(gpioPin, LOW);
}

void apagarLEDs() {
  //Pre: els pins dels LEDs ja estan configurats
  //Post: apaga immediatament els canals RED i IR
  forceLedOff(GPIO_RED);
  forceLedOff(GPIO_IR);
}

void applyLedLevels(uint8_t redLevel, uint8_t irLevel) {
  //Pre: redLevel i irLevel contenen els nivells d'intensitat dels LEDs vermell i infraroig.
  //Post: cada LED queda encès amb el seu nivell corresponent si és > 0, o apagat si el nivell és 0.

  if (redLevel > 0) {  //si el nivell del LED vermell és més gran que 0 aplica aquest valor al DAC

    dacWrite(GPIO_RED, redLevel);
  } else {
    // Si el nivell és 0,  força el LED vermell a apagar-se
    forceLedOff(GPIO_RED);
  }

  // Si el nivell del LED infraroig és més gran que 0 posa aquest valor al DAC
  if (irLevel > 0) {
    dacWrite(GPIO_IR, irLevel);
  } else {
    // Si el nivell és 0, es força el IR a apagar-se
    forceLedOff(GPIO_IR);
  }
}


void IRAM_ATTR isr_drdy() {
  // Pre: s'ha produït una interrupció DRDY de l'ADC
  // Post: es marca que hi ha una dada preparada i es desperta la tasca que l'estigui esperant
  BaseType_t higherPriorityTaskWoken = pdFALSE; //variable que indica si s'ha despertat una tasca amb més prioritat
  g_drdyInterruptFlag = true; //ha rebut una interrupció DRDY
  if (g_adcDataReadySemaphore != nullptr) {
    xSemaphoreGiveFromISR(g_adcDataReadySemaphore, &higherPriorityTaskWoken);
  }
  if (higherPriorityTaskWoken == pdTRUE) {
    portYIELD_FROM_ISR(); //canvi de context si s'ha despertat una tasca més prioritària
  }
}

void detachAdcInterrupt(int gpioPin) {
  // Pre: gpioPin és el pin on pot estar associada la interrupció DRDY de l'ADC
  // Post: si la interrupció estava activada, queda desassociada del pin indicat
  if (!g_adcInterruptAttached) { //si no hi ha cap interrupció associada, no cal fer res
    return;
  }
  detachInterrupt(digitalPinToInterrupt(gpioPin)); //Desassocia la interrupció del pin indicat

  g_adcInterruptAttached = false; 
}

void attachAdcInterrupt(int gpioPin) {
  // Pre: gpioPin és un pin vàlid configurat per rebre el senyal DRDY de l'ADC
  // Post: connecta la interrupció i rearma manualment si DRDY ja era baix

  if (g_adcInterruptAttached) { //si ja hi havia una interrupció activa, la traiem abans de tornar-la a posar
    detachAdcInterrupt(gpioPin); //evita deixar la mateixa interrupció duplicada o mal configurada
  }
  attachInterrupt(digitalPinToInterrupt(gpioPin), isr_drdy, FALLING); //activa la interrupció quan DRDY passa a nivell baix
  g_adcInterruptAttached = true; 

  if (digitalRead(gpioPin) == LOW && g_adcDataReadySemaphore != nullptr) { //si DRDY ja estava baix, hi ha una dada pendent
    g_drdyInterruptFlag = true; //marca manualment que ha arribat un esdeveniment DRDY
    xSemaphoreGive(g_adcDataReadySemaphore); //desperta la tasca d'adquisició 
  }
}

void writeRegister(uint8_t reg, uint32_t value, int numBytes) {
  // Pre: els parametres han de correspondre al registre de desti
  // Post: escriu el valor indicat a l'AD7172
  SPI.beginTransaction(g_spiSettings); //inici comunicació SPI
  digitalWrite(CS_PIN, LOW); //CS baix per iniciar transacció
  SPI.transfer(reg & 0x3F); //envia adreça de registre (6 bits)
  for (int i = numBytes - 1; i >= 0; --i) { //recorrem els bytes de la dada més a la menys significativa
    SPI.transfer((value >> (8 * i)) & 0xFF); //envia el byte corresponent
  }
  digitalWrite(CS_PIN, HIGH); //puja CS=desonnectem
  SPI.endTransaction(); //acaba comunicació SPI
}

uint32_t readRegister(uint8_t reg, int numBytes) {
  //Pre: reg ha de ser llegible i numBytes la seva amplada real
  //Post: retorna el valor llegit de l'ADC.
  SPI.beginTransaction(g_spiSettings); //comença comunicació SPI
  digitalWrite(CS_PIN, LOW); //CS baix per iniciar transacció

  SPI.transfer(0x40 | (reg & 0x3F)); //envia ordre de lectura amb adreça de reg
  uint32_t value = 0;
  for (int i = 0; i < numBytes; ++i) { //recorrem els bytes de la dada de la + a la - significativa
    value = (value << 8) | SPI.transfer(0x00); //desplaça el resultat i hi afegeix el nou byte llegit
  }

  if (!g_holdCsLowForDrdy) { //si no cal mantenir CS actiu, es tanca la comunicació
    digitalWrite(CS_PIN, HIGH); //pujem CS = desaconnectem
  }
  SPI.endTransaction();
  return value; //value és el valor llegit rdel registre
}


void resetADC() {
  //Pre: SPI inicialitzat i CS_PIN configurat com a sortida
  //Post: forca un reset complet de l'ADC
  digitalWrite(CS_PIN, LOW); //CS baix per iniciar el reset
  for (int i = 0; i < 8; ++i) { //envia seguits 8 bytes de 0xFF per forçar reset 
    SPI.transfer(0xFF);
  }
  digitalWrite(CS_PIN, HIGH); //pujem CS per acabar el reset
  vTaskDelay(pdMS_TO_TICKS(2)); //esperem dos ticks
}

float convertirAVolts(long senyalBrut) {
  // Pre: senyalBrut ha de ser una lectura valida de l'ADC
  // Post: converteix el codi brut a volts segons la referència i resolució de l'ADC
  return (static_cast<float>(senyalBrut) * ADC_REFERENCE_VOLTAGE) / ADC_MAX_CODE;
}

bool setupADC() {
  //Pre: SPI i els pins del convertidor han d'estar disponibles
  //Post: configura l'AD7172 i diu si la inicialitzacio ha anat be
  SPI.begin(SPI_SCLK_PIN, SPI_MISO_PIN, SPI_MOSI_PIN, CS_PIN);
  Serial.println("\n--- INICIALITZANT SENSOR NIRS (AD7172-2) ---");
  resetADC();

  const uint16_t id = readRegister(REG_ID, 2);
  if ((id & 0xFFF0) != 0x00D0) {
    Serial.printf("Error de connexio amb l'ADC. ID llegit: 0x%04X\n", id);
    return false;
  }
  //configura els registres de canal 0, filtre, setup i el mode de funcionament 
  writeRegister(REG_CH0, 0x8001, 2);
  writeRegister(REG_FILT0, 0x000B, 2);
  writeRegister(REG_SETUP0, 0x0020, 2);
  writeRegister(REG_ADCMODE, 0x8000, 2);
  Serial.println("Configuracio finalitzada a 500 SPS.");
  return true;
}

void systemInit() {
  //Pre: el port sèrie ja disponible
  //Post: informa per serial l'arrencada del sistema
  Serial.println("\n--- ARRANCADA GENERAL DEL SISTEMA ---");
  Serial.println("Mode PCB real actiu.");
  Serial.println("Patro: adquisicio per DRDY amb fases RED, ambient, IR i ambient.");
}

void hardwareInit() {
  //Pre: el maquinari de l'ESP32 s'ha de poder configurar
  //Post: deixa pins i sortides principals preparats
  pinMode(CS_PIN, OUTPUT); //CS com a sortida per controlar l'ADC
  digitalWrite(CS_PIN, HIGH);
  pinMode(ADC_DRDY_PIN, INPUT); //DRDY com a entrada per llegir 
  apagarLEDs();
  Serial.println("Hardware inicialitzat.");
}

void processingInit() {
  //Pre: el sistema ja està inicialitzat
  //Post: els filtres de processament i les variables globals de SmO2 queden preparades
  inicialitzarFiltre(g_redFilter); 
  inicialitzarFiltre(g_irFilter);
  g_smo2Baseline = {}; //reinicia estat baseline Smo2
  g_latestSmO2 = {}; //reinicia resultat últim Smo2
}

void createQueue() {
  //Pre: FreeRTOS ha d'estar operatiu
  //Post: crea la cua principal de frames optics
  g_opticalFrameQueue = xQueueCreate(OPTICAL_QUEUE_LENGTH, sizeof(OpticalFrame));
  if (g_opticalFrameQueue == nullptr) {
    Serial.println("Error: no s'ha pogut crear la cua OpticalFrame.");
  }
}

void createMutex() {
  // Pre: FreeRTOS ha d'estar operatiu
  // Post: crea el mutex del resultat d'SmO2 compartit entre tasques
  g_smO2Mutex = xSemaphoreCreateMutex();
  if (g_smO2Mutex == nullptr) {
    Serial.println("Error: no s'ha pogut crear el mutex de SmO2.");
  }
}

void createAdcSemaphore() {
  // Pre: FreeRTOS ha d'estar operatiu
  // Post: crea el semàfor que sincronitza DRDY amb l'adquisició
  g_adcDataReadySemaphore = xSemaphoreCreateBinary();
  if (g_adcDataReadySemaphore == nullptr) {
    Serial.println("Error: no s'ha pogut crear el semafor de DRDY.");
  }
}

void createRTOSObjects() {
  //Pre: aquests recursos encara no s'han d'haver creat.
  //Post: crea els objectes de FreeRTOS necessaris per a la comunicació entre tasques i interrupcions
  createQueue();
  createMutex();
  createAdcSemaphore();
}

void adcInit() {
  // Pre: pins i comunicació bàsica preparats
  // Post: adc llest per llegir sempre dades reals
  g_adcReady = setupADC(); //configura l'ADC i marca si ha anat be
  if (!g_adcReady) {
    return;
  }
  //si l'ADC està preparat, connecta la interrupció de DRDY i manté CS baix per llegir contínuament
  g_holdCsLowForDrdy = true;
  digitalWrite(CS_PIN, LOW);
  attachAdcInterrupt(ADC_DRDY_PIN);
  Serial.println("ADC preparat i interrupcio de DRDY activa.");
}

bool getSmO2(SmO2Result& resultat) {
  // Pre: resultat ha de ser vàlid 
  // Post: copia l'ultim resultat disponible si es pot accedir al mutex
  if (g_smO2Mutex == nullptr) {
    return false;
  }
  if (xSemaphoreTake(g_smO2Mutex, pdMS_TO_TICKS(SMO2_MUTEX_TIMEOUT_MS)) != pdTRUE) {
    return false; //s'intenta accedir al mutex però com està bloquejat retornem false
  }
  resultat = g_latestSmO2; //guardem últim valor de SmO2 
  xSemaphoreGive(g_smO2Mutex);  //alliberem el mutex 
  return true; //la lectura ha anat bé
}

void updateSmO2(const SmO2Result& resultat) {
  // Pre: resultat ha de contenir una telemetria consistent
  // Post: actualitza la copia global protegida pel mutex
  if (g_smO2Mutex == nullptr) { //mutex ha d'existir
    return;
  }
  if (xSemaphoreTake(g_smO2Mutex, pdMS_TO_TICKS(SMO2_MUTEX_TIMEOUT_MS)) == pdTRUE) {
    g_latestSmO2 = resultat; //guarda el nou Smo2
    xSemaphoreGive(g_smO2Mutex); //allibera el mutex
  }
}

void pushFrameToQueue(const OpticalFrame& frame) {
  //Pre: frame ha de contenir un frame òptic complet i vàlid
  //Post: afegeix frame a la cua; si la cua està plena, descarta el més antic i hi posa el nou
  OpticalFrame discarded = {}; //frame temporal per retirar el mes antic si la cua esta plena
  if (xQueueSend(g_opticalFrameQueue, &frame, 0) == pdTRUE) {
    return; //si ha pogut afegir el frame a la cua acaba
  }
  xQueueReceive(g_opticalFrameQueue, &discarded, 0); //si la cua esta plena, elimina el frame mes antic
  xQueueSend(g_opticalFrameQueue, &frame, 0); //afegeix el frame nou
}

float readAdcDataVoltsFromDrdyPin(uint32_t& adcDataRaw) {
  // Pre: adcDataRaw és una referència vàlida
  // Post: llegeix DATA i reconstrueix la tensió aplicada a AIN1 
  detachAdcInterrupt(ADC_DRDY_PIN);  //desconnexió temporal de DRDY
  adcDataRaw = readRegister(REG_DATA, 3); //llegeix els 3 bytes de dades 
  const float adcDifferentialVoltage = convertirAVolts(static_cast<long>(adcDataRaw)); //valor brut a tensió diferencial
  const float ain1Voltage = limitarEntre( //reconstrucció del voltatge AIN1. ADC veu dif=ain0-ain1 -> sabem dif i ain0 -> ain1=ain0-dif
    ADC_REFERENCE_VOLTAGE - adcDifferentialVoltage,
    0.0f,
    ADC_REFERENCE_VOLTAGE
  ); //reconstrueix la tensio real aplicada a AIN1
  attachAdcInterrupt(ADC_DRDY_PIN); //reconnecta DRDY 
  return ain1Voltage;
}

void applyAcquisitionPhase(AcquisitionPhase phase) {
 //Pre: phase indica la fase que toca ara (RedOn -> RedAmbient -> IrOn -> IrAmbient)
  //Post: aplica al DAC el nivell del LED corresponent a la fase, o apaga els LEDs si és una fase d'ambient
  switch (phase) {
    case AcquisitionPhase::RedOn:
      applyLedLevels(RED_DAC_LEVEL, 0);
      return;
    case AcquisitionPhase::IrOn:
      applyLedLevels(0, IR_DAC_LEVEL);
      return;
    case AcquisitionPhase::RedAmbient:
    case AcquisitionPhase::IrAmbient:
    default:
      apagarLEDs();
      return;
  }
}

bool waitForDrdyEvent() {
  // Pre: el semàfor DRDY existeix
  // Post: retorna true si ha arribat un esdeveniment DRDY confirmat
  if (xSemaphoreTake(g_adcDataReadySemaphore, portMAX_DELAY) != pdTRUE) {
    return false;
  }
  if (!g_drdyInterruptFlag) {
    return false;
  }
  g_drdyInterruptFlag = false;
  return true;
}

void startRedPhase() {
  // Pre: comença un cicle nou
  // Post: activa la fase RED i prepara el frame següent
  g_acquisitionPhase = AcquisitionPhase::RedOn;
  applyAcquisitionPhase(g_acquisitionPhase);
}

void pushCurrentFrameToQueue() {
  //Pre: g_currentFrame ha de contenir un frame complet i vàlid
  //Post: afegeix g_currentFrame a la cua, descartant el més antic si la cua està plena
  pushFrameToQueue(g_currentFrame);
}

void advanceAcquisitionPhase(float lecturaVolts) {
  //Pre: lecturaVolts pertany a la fase actual
  //Post: avança l'adquisició i completa el frame actual quan toca
  switch (g_acquisitionPhase) {
    case AcquisitionPhase::RedOn:
      g_currentFrame = {};
      g_currentFrame.red_raw = lecturaVolts;
      g_acquisitionPhase = AcquisitionPhase::RedAmbient;
      applyAcquisitionPhase(g_acquisitionPhase);
      return;
    case AcquisitionPhase::RedAmbient:
      g_currentFrame.dark_after_red_raw = lecturaVolts;
      g_acquisitionPhase = AcquisitionPhase::IrOn;
      applyAcquisitionPhase(g_acquisitionPhase);
      return;
    case AcquisitionPhase::IrOn:
      g_currentFrame.ir_raw = lecturaVolts;
      g_acquisitionPhase = AcquisitionPhase::IrAmbient;
      applyAcquisitionPhase(g_acquisitionPhase);
      return;
    case AcquisitionPhase::IrAmbient:
      g_currentFrame.dark_after_ir_raw = lecturaVolts;
      g_currentFrame.valid = true;
      pushCurrentFrameToQueue();
      startRedPhase();
      return;
    default:
      startRedPhase();
      return;
  }
}

void logResultat(const SmO2Result& resultat) {
  // Pre: resultat conté les lectures i el càlcul de SmO2 que es volen mostrar.
  // Post: es mostra el resultat pel port sèrie com a màxim cada SERIAL_LOG_INTERVAL_MS.

  static uint32_t lastLogMs = 0;
  const uint32_t nowMs = millis();
  if (nowMs - lastLogMs < SERIAL_LOG_INTERVAL_MS) {
    return;
  }
  lastLogMs = nowMs;
  // Mostra les lectures crues i ambientals dels LEDs RED i IR 
  Serial.print("Red = ");
  Serial.print(resultat.redRaw, 6);
  Serial.print(" V | Red ambient = ");
  Serial.print(resultat.redAmbientRaw, 6);
  Serial.print(" V | Ir = ");
  Serial.print(resultat.irRaw, 6);
  Serial.print(" V | Ir ambient = ");
  Serial.print(resultat.irAmbientRaw, 6);
  Serial.println();
  //Mostra valors nets
  Serial.print("Red net = ");
  Serial.print(resultat.redAmbientRaw - resultat.redRaw, 6);
  Serial.print(" V | Ir net = ");
  Serial.print(resultat.irAmbientRaw - resultat.irRaw, 6);
  Serial.println(" V");

  //Si el resultat és vàlid, mostra el valor Smo2
  if (resultat.valid) {
    Serial.print("SmO2 = ");
    Serial.println(resultat.smO2, 6);
  } else {
    Serial.println("SmO2 = NaN");
  }
}

bool isUsableNetSignal(float redNet, float irNet) {
  // Pre: redNet i irNet provenen de la mateixa finestra temporal.
  // Post: retorna true només si els dos canals tenen senyal físicament útil.
  if (!isfinite(redNet) || !isfinite(irNet)) {
    return false;
  }
  if (redNet < MIN_USABLE_NET_SIGNAL_V || irNet < MIN_USABLE_NET_SIGNAL_V) {
    return false;
  }
  if (redNet > MAX_USABLE_NET_SIGNAL_V || irNet > MAX_USABLE_NET_SIGNAL_V) {
    return false;
  }
  return true;
}

void collectWindowSamplesUntil(TickType_t windowEndTick, ProcessingWindowStats& stats) {
  // Pre: stats ha estat ben inicialitzat i windowEndTick marca el final de la finestra
  // Post: acumula mostres fins arribar al final temporal fix de la finestra
  OpticalFrame frame = {};
  while (true) {
    const TickType_t nowTick = xTaskGetTickCount();
    if (nowTick >= windowEndTick) {
      return;
    }

    const TickType_t remainingTicks = windowEndTick - nowTick;
    if (xQueueReceive(g_opticalFrameQueue, &frame, remainingTicks) != pdTRUE) {
      return; //si no arriba cap frame abans del final, tanquem la finestra
    }
    addFrameToWindow(frame, stats); //afegeix frame actual a les estadístiques de la finestra
  }
}

void publishProcessingResult(const SmO2Result& resultat) {
  //Pre: resultat ha de contenir el resultat final que enviarem i visualitzarem
  // Post: publica el resultat per a la resta del sistema 
  updateSmO2(resultat); //actualitza el resultat global protegit pel mutex
  logResultat(resultat);
  if (g_taskBleHandle != nullptr) { //si TaskBle està creada, li notifica sobre el nou resultat disponible
    xTaskNotifyGive(g_taskBleHandle);
  }
}

void TaskAcquisition(void* parameter) {
   // Pre: s'executa com a tasca dedicada d'adquisicio
  // Post: mante viu el cicle RED/IR i omple la cua de frames optics
  (void)parameter; //es un parametre obligat per FreeRTOS pero no el fem servir
  g_currentFrame = {};
  startRedPhase();
  g_samplesToDiscard = ADC_SETTLE_SAMPLES_AFTER_PHASE_CHANGE;

  for (;;) {
    if (!g_adcReady || g_opticalFrameQueue == nullptr || g_adcDataReadySemaphore == nullptr) { //comprova que l'adquisició tingui tots els recursos necessaris
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }

    if (!waitForDrdyEvent()) {
      continue;
    }

    uint32_t adcDataRaw = 0;
    const float lecturaVolts = readAdcDataVoltsFromDrdyPin(adcDataRaw);
    if (g_samplesToDiscard > 0) {
      --g_samplesToDiscard;
      continue;
    }

    advanceAcquisitionPhase(lecturaVolts);
    g_samplesToDiscard = ADC_SETTLE_SAMPLES_AFTER_PHASE_CHANGE;
  }
}

void TaskProcessing(void* parameter) {
  //Pre: la cua de frames ja ha d'estar preparada
  //Post: va processant frames, calcula la SmO2 i publica el resultat
  (void)parameter;

  const TickType_t processingIntervalTicks = pdMS_TO_TICKS(PROCESSING_INTERVAL_MS);
  TickType_t lastWindowWakeTick = xTaskGetTickCount();

  for (;;) {
    if (g_opticalFrameQueue == nullptr) { //si la cua no existeix encara, espera una mica i torna a provar
      vTaskDelay(pdMS_TO_TICKS(10));
      lastWindowWakeTick = xTaskGetTickCount();
      continue;
    }

    ProcessingWindowStats stats = initProcessingWindow();
    const TickType_t windowEndTick = lastWindowWakeTick + processingIntervalTicks;
    collectWindowSamplesUntil(windowEndTick, stats); //afegeix les mostres rebudes a la finestra
    SmO2Result resultat = buildSmO2ResultFromWindow(stats);     // Crea un resultat inicial a partir de les dades de la finestra

    if (stats.windowSamples == 0) {
      vTaskDelayUntil(&lastWindowWakeTick, processingIntervalTicks);
      continue;
    }

    const float redNetAverage = stats.redNetAccum / static_cast<float>(stats.windowSamples);
    const float irNetAverage = stats.irNetAccum / static_cast<float>(stats.windowSamples);

    if (!isUsableNetSignal(redNetAverage, irNetAverage)) {
      publishProcessingResult(resultat);
      vTaskDelayUntil(&lastWindowWakeTick, processingIntervalTicks);
      continue;
    }

    // Si la finestra conté mostres vàlides, es poden filtrar (filtre red i ir)
    if (stats.windowSamples > 0) {
      const float redFiltrat = filtrar(
        g_redFilter,
        redNetAverage
      );
      const float irFiltrat = filtrar(
        g_irFilter,
        irNetAverage
      );
      // Comprova si els filtres ja tenen prou mostres per donar un resultat estable

      const bool filtersReady =
        g_redFilter.sampleCount >= MovingAverageFilter::WINDOW_SIZE &&
        g_irFilter.sampleCount >= MovingAverageFilter::WINDOW_SIZE;

      // Calcula la SmO2 a partir dels valors filtrats

      resultat = calcularSmO2(
        redFiltrat,
        irFiltrat,
        filtersReady,
        g_smo2Baseline,
        SMO2_INITIAL_REFERENCE_PERCENT
      );
      //guarda al resultat les últimes lectures crues i ambientals utilitzades.

      resultat.redRaw = stats.lastRedRaw;
      resultat.redAmbientRaw = stats.lastRedAmbientRaw;
      resultat.irRaw = stats.lastIrRaw;
      resultat.irAmbientRaw = stats.lastIrAmbientRaw;
      resultat.timestamp_ms = millis();
    }
    //publica el resultat perquè altres parts del programa el pugui utilitzar
    publishProcessingResult(resultat);
    vTaskDelayUntil(&lastWindowWakeTick, processingIntervalTicks);
  }
}

void TaskBLE(void* parameter) {
  //Pre: BLE ha d'estar inicialitzat i la tasca ha de poder rebre notificacions
  //Post: envia els resultats nous quan se li notifica
  (void)parameter; //parametre obligatori que no utilitzem
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY); //espera a que TaskProcessing li avisi de que té un nou SmO2Result per publicar
    SmO2Result resultat = {}; //estructura on guardar l'ultim resultat disponible
    if (getSmO2(resultat)) { //si es pot obtenir correctament l'ultim resultat
      enviarBLEAmbSmO2(resultat); //l'envia per BLE
    }
  }
}

bool canCreateTasks() {
  // Pre: cap
  // Post: diu si ja es poden crear les tres tasques principals
  //Comprova que ADC preparat, cua creada, mutex creat i semàfor creat i no nullptr
  return g_adcReady &&
    g_adcDataReadySemaphore != nullptr &&
    g_opticalFrameQueue != nullptr &&
    g_smO2Mutex != nullptr;
}

void createTasks() {
  // Pre: els recursos compartits basics ja han d'existir
  // Post: crea les tasques principals si tot esta llest
  if (!canCreateTasks()) {
    Serial.println("No es poden crear les tasques: inicialitzacio incompleta.");
    return;
  }

  const BaseType_t acqOk = xTaskCreatePinnedToCore(
    TaskAcquisition,
    "TaskAcquisition",
    4096,
    nullptr,
    ACQUISITION_PRIORITY,
    nullptr,
    ACQUISITION_CORE
  );
  const BaseType_t procOk = xTaskCreatePinnedToCore(
    TaskProcessing,
    "TaskProcessing",
    4096,
    nullptr,
    PROCESSING_PRIORITY,
    nullptr,
    PROCESSING_CORE
  );
  const BaseType_t bleOk = xTaskCreatePinnedToCore(
    TaskBLE,
    "TaskBLE",
    4096,
    nullptr,
    BLE_PRIORITY,
    &g_taskBleHandle,
    BLE_CORE
  );

  if (acqOk == pdPASS && procOk == pdPASS && bleOk == pdPASS) {
    Serial.println("Tasques FreeRTOS creades.");
  } else {
    Serial.println("Error: alguna tasca FreeRTOS no s'ha pogut crear.");
  }
}

void setup() {
  //Pre: Arduino crida setup() una sola vegada
  //Post: deixa maquinari, BLE, processament i tasques inicialitzats
  apagarLEDs(); //força l'immediat apagat dels LEDs
  Serial.begin(115200);
  Serial.printf("Memory Usage\nInitial Free Heap: %u bytes\n", xPortGetFreeHeapSize());

  systemInit();  //inicia comunicació serial
  hardwareInit();  //configura pins i deixa el maquinari preparat
  createRTOSObjects(); //crea cua, mutex i semàfor de l'RTOS
  adcInit(); //inicialitza el ADC
  setupBLE(); //configura el BLE
  processingInit();  //inicialitza el processament
  createTasks(); //crea les tasques (adquisició, processament i BLE)
}

void loop() {
  // Pre: el flux principal viu dins les tasques
  // Post: manté el contracte d'Arduino sense afegir feina extra
}

/*
#include <Arduino.h>

// Definició dels pins
const int pin25 = 25;
const int pin26 = 26;

void setup() {
  // Configura els pins com a sortida
  pinMode(pin25, OUTPUT);
  pinMode(pin26, OUTPUT);
  // Posa els pins a nivell baix (0V)
  digitalWrite(pin25, LOW);
  digitalWrite(pin26, LOW);
}

void loop() {
}

*/
