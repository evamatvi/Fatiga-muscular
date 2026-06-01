#include "processing.h"
#include <Arduino.h>
#include <math.h>

namespace {  //namespace anònim per agrupar funcions internes visibles nomes dins d'aquest fitxer

bool inicialitzarBaselineSiCal(
  float red,
  float ir,
  SmO2BaselineState& baseline,
  float referenceSmO2Percent
) {
  //Pre: red i ir són vàlids
  //Post: si baseline no estava inicialitzat, guarda la referència inicial i retorna true; si ja estava preparat, no el modifica i retorna false
  if (baseline.ready) {
    return false;
  }

  baseline.red = red; //guarda el red de referencia
  baseline.ir = ir; //guarda l'ir de referencia
  const float referenceFraction = limitarEntre(referenceSmO2Percent / 100.0f, 0.0f, 1.0f); //converteix la SmO2 inicial a fraccio
  baseline.o2Hb = TOTAL_HEMOGLOBIN_CONCENTRATION * referenceFraction; //estima O2Hb inicial
  baseline.hhb = TOTAL_HEMOGLOBIN_CONCENTRATION * (1.0f - referenceFraction); //estima HHb inicial
  baseline.ready = true; //marca que el baseline ja esta preparat
  return true;
}

bool calcularCanviConcentracions(
  float red,
  float ir,
  float baselineRed,
  float baselineIr,
  float& deltaO2Hb,
  float& deltaHHb
) {
  // Pre: red i ir han de ser valids i tenir baseline disponible
  // Post: calcula el canvi d'O2Hb i HHb si la matriu es pot resoldre
  const float deltaA660 = calcularDeltaAbsorbancia(red, baselineRed); //canvi d'absorbancia al canal 660
  const float deltaA850 = calcularDeltaAbsorbancia(ir, baselineIr); //canvi d'absorbancia al canal 850

  const float detM = (EPS_O2HB_660 * EPS_HHB_850) - (EPS_HHB_660 * EPS_O2HB_850); //determinant de la matriu
  if (fabsf(detM) < 1e-9f) {
    return false;
  }

  const float invDet = 1.0f / detM; //inversa del determinant
  deltaO2Hb = invDet * ((EPS_HHB_850 * deltaA660) - (EPS_HHB_660 * deltaA850)); //resol el canvi d'O2Hb
  deltaHHb = invDet * ((-EPS_O2HB_850 * deltaA660) + (EPS_O2HB_660 * deltaA850)); //resol el canvi d'HHb

  deltaO2Hb *= SMO2_DELTA_GAIN; //aplica el guany empiric
  deltaHHb *= SMO2_DELTA_GAIN; //aplica el guany empiric
  return true;
}

float calcularPercentatgeSmO2(float absoluteO2Hb, float absoluteHHb) {
  //pre: les concentracions absolutes han de tenir sentit fisic
  //post: retorna la SmO2 en percentatge o NaN si no es pot calcular
  if (absoluteO2Hb < 0.0f || absoluteHHb < 0.0f) {
    return NAN; //si alguna concentració és negativa, no és vàlida
  }
  const float denom = absoluteO2Hb + absoluteHHb; //hemoglobina total = oxigenada + desoxigenada
  if (fabsf(denom) < 1e-9f) {
    return NAN; //evita dividir per zero o per un valor massa petit
  }
  return (absoluteO2Hb / denom) * 100.0f; //percentatge d'hemoglobina oxigenada respecta el total
}

}  // namespace

void inicialitzarFiltre(MovingAverageFilter& filter) {
  //Pre: filter és vàlid i editable
  //Post: filtre reiniciat amb buffer i contador a 0
  for (int i = 0; i < MovingAverageFilter::WINDOW_SIZE; ++i) { //recorre tot el buffer
    filter.buffer[i] = 0.0f; //totes les posicions del buffer a 0
  }
  filter.idx = 0; //reinicia índex estructura
  filter.sampleCount = 0; //encara no hi ha mostres reals acumulades
}

float filtrar(MovingAverageFilter& filter, float nouValor) {
  // Pre: filter ha d'haver-se inicialitzat abans
  // Post: afegeix la mostra i retorna la mitjana actual
  if (filter.sampleCount == 0) {
    for (int i = 0; i < MovingAverageFilter::WINDOW_SIZE; ++i) {
      filter.buffer[i] = nouValor; //omple inicialment tot el buffer amb el primer valor
    }
    filter.idx = 0; //reinicia index
    filter.sampleCount = MovingAverageFilter::WINDOW_SIZE; //marca el filtre com a ple
    return nouValor;
  }

  filter.buffer[filter.idx] = nouValor; //substitueix la mostra més àntiga
  filter.idx = (filter.idx + 1) % MovingAverageFilter::WINDOW_SIZE; //avança circularment dins el buffer
  if (filter.sampleCount < MovingAverageFilter::WINDOW_SIZE) {
    ++filter.sampleCount;
  }

  float suma = 0.0f;
  for (int i = 0; i < filter.sampleCount; ++i) {
    suma += filter.buffer[i]; //acumula les mostres disponibles
  }
  if (filter.sampleCount == 0) {
    return 0.0f;
  }
  return suma / static_cast<float>(filter.sampleCount);
}

float limitarEntre(float valor, float minim, float maxim) {
  // Pre: minim ha de ser menor o igual que maxim
  // Post: limita el valor dins l'interval
  if (valor < minim) {
    return minim;
  }
  if (valor > maxim) {
    return maxim;
  }
  return valor;
}

float limitarMinim(float valor, float minim) {
  //Pre: minim és un llindar vàlid
  //Post: garanteix que el resultat no baixa de mínim
  return (valor < minim) ? minim : valor;
}

float calcularDeltaAbsorbancia(float intensitat, float intensitatBase) {
  // Pre: intensitat i intensitatBase han de correspondre al mateix canal òptic
  // Post: calcula el canvi d'absorbància respecte la referència
  float i = limitarMinim(intensitat, MIN_INTENSITY); //evita dividir per valors massa petits
  float i0 = limitarMinim(intensitatBase, MIN_INTENSITY); //evita problemes si la referencia es molt baixa
  return log10f(i0 / i); //'io' és la Iref (baseline) i 'i' és la intensitat actual mesurada
}

SmO2Result calcularSmO2(
  float red,
  float ir,
  bool filtersReady,
  SmO2BaselineState& baseline,
  float referenceSmO2Percent
) {
  // Pre: red i ir han de venir de la mateixa finestra temporal
  // Post: intenta calcular la SmO2 i marca si el resultat es vàlid
  SmO2Result resultat = {}; //resultat inicial invalid per defecte

  if (!filtersReady || red < MIN_NET_SIGNAL_V || ir < MIN_NET_SIGNAL_V) { //comprova que el senyal és vàlid
    return resultat;
  }

  // La primera mostra vàlida només serveix per fixar la referència inicial;
  // el càlcul d'SmO2 comença a partir de la següent mostra.
  if (inicialitzarBaselineSiCal(
        red, ir,
        baseline,
        referenceSmO2Percent
      )) {
    return resultat;
  }

  float deltaO2Hb = 0.0f; //canvi estimat d'hemoglobina oxigenada
  float deltaHHb = 0.0f; //canvi estimat d'hemoglobina desoxigenada
  if (!calcularCanviConcentracions(red, ir, baseline.red, baseline.ir, deltaO2Hb, deltaHHb)) {
    return resultat;
  }

  const float absoluteO2Hb = baseline.o2Hb + deltaO2Hb; //concentracio absoluta final d'O2Hb
  const float absoluteHHb = baseline.hhb + deltaHHb; //concentracio absoluta final d'HHb
  const float smO2 = calcularPercentatgeSmO2(absoluteO2Hb, absoluteHHb); //percentatge final de SmO2
  if (!isfinite(smO2)) {
    baseline.ready = false; //si el contacte ha canviat massa, forcem una nova referencia
    return resultat;
  }

  resultat.smO2 = limitarEntre(smO2, 0.0f, 100.0f); //limita el resultat entre 0 i 100
  resultat.valid = true; //marca el resultat com a valid
  return resultat;
} 

ProcessingWindowStats initProcessingWindow() {
  //Pre: --
  //Post: crea una finestra de processament buida
  ProcessingWindowStats stats = {};
  return stats;
}

void addFrameToWindow(const OpticalFrame& frame, ProcessingWindowStats& stats) {
  // Pre: stats ha d'haver-se inicialitzat abans
  // Post: si el frame és vàlid, l'acumula dins la finestra
  if (!frame.valid) {
    return;
  }

  stats.lastRedRaw = frame.red_raw; //guarda l'última lectura red
  stats.lastRedAmbientRaw = frame.dark_after_red_raw; //guarda l'últim ambient red
  stats.lastIrRaw = frame.ir_raw; //guarda l'última lectura ir
  stats.lastIrAmbientRaw = frame.dark_after_ir_raw; //guarda l'últim ambient ir
  stats.redNetAccum += frame.dark_after_red_raw - frame.red_raw; //acumula senyal net red
  stats.irNetAccum += frame.dark_after_ir_raw - frame.ir_raw; //acumula senyal net ir
  ++stats.windowSamples; //suma una mostra vàlida
}

SmO2Result buildSmO2ResultFromWindow(const ProcessingWindowStats& stats) {
  // Pre: stats ha de resumir una finestra ja tancada
  // Post: crea un resultat base amb l'última telemetria disponible
  SmO2Result resultat = {};
  resultat.timestamp_ms = millis(); //marca temporal del resultat

  if (stats.windowSamples == 0) { //si finestra no té mostres vàlides
    return resultat;
  }

  resultat.redRaw = stats.lastRedRaw; //ultima lectura red
  resultat.redAmbientRaw = stats.lastRedAmbientRaw; //ultim ambient red
  resultat.irRaw = stats.lastIrRaw; //ultima lectura ir
  resultat.irAmbientRaw = stats.lastIrAmbientRaw; //ultim ambient ir
  return resultat;
}
