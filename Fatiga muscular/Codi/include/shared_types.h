#pragma once
#include <stdint.h>

// Aquest fitxer recull els tipus i constants compartits entre moduls.

// Constants compartides del sistema NIRS real.
constexpr float ADC_REFERENCE_VOLTAGE = 2.5f;
constexpr float ADC_MAX_CODE = 16777215.0f;

// Constants del calcul d'SmO2
constexpr float EPS_O2HB_660 = 320.0f;
constexpr float EPS_HHB_660 = 3200.0f;
constexpr float EPS_O2HB_850 = 1100.0f;
constexpr float EPS_HHB_850 = 800.0f;
constexpr float MIN_INTENSITY = 1e-6f;
constexpr float TOTAL_HEMOGLOBIN_CONCENTRATION = 1.8e-4f;

// Pre: representa un cicle complet RED + IR ja adquirit. És la dada d'entrada al processament
// Post: agrupa les quatre lectures optiques d'un frame
struct OpticalFrame {
  float red_raw; //llum vermell amb el LED R encès
  float dark_after_red_raw; //llum ambient després de la fase RED
  float ir_raw; //llum IR amb el LED IR encès
  float dark_after_ir_raw; //llum ambient després de la fase IR ¡, sense llum activa
  bool valid; //Indica si el frame és vàlid i es pot processar
};

// Pre: identifica una fase valida del cicle optic.
// Post: permet descriure en quin punt del cicle estem.
enum class AcquisitionPhase : uint8_t {
  RedOn = 0, //fase LED vermell on
  RedAmbient = 1, //fase llum ambient del canal vermell
  IrOn = 2, //fase LED IR encès
  IrAmbient = 3 //fae llum ambient canal IR
};

// Pre: conte el resultat mes recent calculat o publicable. És el resultat després del processament. 
// Post: reuneix les dades que comparteixen processament, BLE i serial.
struct SmO2Result {
  uint32_t timestamp_ms; //quan he generat el resultat
  float redRaw; //última lectura RAW del canal vermell
  float redAmbientRaw; //última lectura del canal vermell
  float irRaw; //última lectura del canal IR
  float irAmbientRaw; //última lectura ambient associada al canal IR
  float smO2; //valor d'SmO2 calculat
  bool valid; //indica si el càlcul Smo2 és vàlid
};

// Pre: representa un filtre de mitjana mobil
// Post: conserva l'historial minim per suavitzar mostres
struct MovingAverageFilter {
  static constexpr int WINDOW_SIZE = 10; //nombre de mostres que guarda el filtre
  float buffer[WINDOW_SIZE]; //vector de les últimes mostres
  int idx; //posició actual on s'escriu la nova mostra
  int sampleCount; //quantes mostres vàlides tenim guardades
};

// Pre: guarda la referencia inicial del calcul d'SmO2.
// Post: agrupa l'estat minim necessari per mantenir el baseline.
struct SmO2BaselineState {
  bool ready; //indica si el baseline s'ha actualitzat
  float red; //valor de ref inicial canal REd
  float ir;  //valor de ref inicial canal IR
  float o2Hb; //concentració inicial estimada d'HbO2
  float hhb; //concentració inicial estimada de Hhb
};

// Pre: resumeix una finestra de frames ja acumulats.
// Post: concentra els valors necessaris per calcular la SmO2.
struct ProcessingWindowStats {
  float lastRedRaw;       //última lectura RAW RED de la finestra
  float lastRedAmbientRaw; // última lectura ambient RED de la finestra
  float lastIrRaw;         // última lectura RAW IR de la finestra
  float lastIrAmbientRaw;  // última lectura ambient IR de la finestra
  float redNetAccum;       // suma acumulada del senyal net RED dins la finestra
  float irNetAccum;        // suma acumulada del senyal net IR dins la finestra
  uint16_t windowSamples;  // nombre de mostres acumulades a la finestra
};
