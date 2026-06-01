#pragma once
#include "shared_types.h"

// Constants del calcul d'SmO2.
constexpr float MIN_NET_SIGNAL_V = 0.00001f; //senyal min de RED i IR després de restar ambient
//Constants per calibrar la gràfica
constexpr float SMO2_INITIAL_REFERENCE_PERCENT = 92.6f; //valor de ref quan comencem a calcular el SmO2
constexpr float SMO2_DELTA_GAIN = 2.35f; // guany empíric que amplifica els canvis calculats d'O2Hb i HHb

//Pre: filter és vàlid i editable
//Post: filtre reiniciat amb buffer i contador a 0
void inicialitzarFiltre(MovingAverageFilter& filter);

// Pre: filter ha d'haver-se inicialitzat abans
// Post: afegeix la mostra i retorna la mitjana actual
float filtrar(MovingAverageFilter& filter, float nouValor);

// Pre: minim ha de ser menor o igual que maxim
// Post: limita el valor dins l'interval
float limitarEntre(float valor, float minim, float maxim);

//Pre: minim és un llindar vàlid
//Post: garanteix que el resultat no baixa de mínim
float limitarMinim(float valor, float minim);

// Pre: intensitat i intensitatBase han de correspondre al mateix canal òptic
// Post: calcula el canvi d'absorbància respecte la referència
float calcularDeltaAbsorbancia(float intensitat, float intensitatBase);

 // Pre: red i ir han de venir de la mateixa finestra temporal
// Post: intenta calcular la SmO2 i marca si el resultat es vàlid
SmO2Result calcularSmO2(
  float red,
  float ir,
  bool filtersReady,
  SmO2BaselineState& baseline,
  float referenceSmO2Percent
);

//Pre: --
//Post: crea una finestra de processament buida
ProcessingWindowStats initProcessingWindow();

// Pre: stats ha d'haver-se inicialitzat abans
// Post: si el frame és vàlid, l'acumula dins la finestra
void addFrameToWindow(const OpticalFrame& frame, ProcessingWindowStats& stats);

// Pre: stats ha de resumir una finestra ja tancada
// Post: crea un resultat base amb l'última telemetria disponible
SmO2Result buildSmO2ResultFromWindow(const ProcessingWindowStats& stats);
