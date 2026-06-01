#include "ble.h"

#include <Arduino.h>
#include <NimBLEDevice.h>

namespace {  //namespace anònim agrupa funcions internes visibles només dins d'aquest fitxer

NimBLEServer* g_server = nullptr; //punter al servidor BLE principal
NimBLECharacteristic* g_characteristic = nullptr; //punter a la characteristic BLE on escrivim les dades a enviar
bool g_deviceConnected = false; //indica si hi ha un client connectat per BLE

class ServerCallbacks : public NimBLEServerCallbacks { //classe que implementa les callbacks per gestionar connexions i desconnexions BLE
  void onConnect(NimBLEServer* server, NimBLEConnInfo& connInfo) override {
      //Pre: hi ha un client BLE connectat al servidor
      //Post: es marca que hi ha connexió activa i s'informa per serial
    (void)server; //no fem servir el paràmetre però la llibreria el passa automàticament
    (void)connInfo; //no fem servir

    g_deviceConnected = true;//guardem que ara sí que hi ha un client connectat
    Serial.println("BLE: Client connectat!");
  }
  void onDisconnect(NimBLEServer* server, NimBLEConnInfo& connInfo, int reason) override {
    //Pre: un client BLE s'ha desconnectat del servidor
    //Post: es marca que no hi ha connexió i es reactiva l'advertising
    (void)server; //no fem servir
    (void)connInfo; //no fem servir
    (void)reason; //no fem servir

    g_deviceConnected = false; //guardem que no hi ha cap client connectat
    Serial.println("BLE: Client desconnectat. Tornant a advertise...");

    NimBLEDevice::startAdvertising();//reprenem l'advertising per permetre noves connexions.
  }
};

}  // namespace

void setupBLE() {
  //pre: la pila BLE de l'ESP32 ha d'estar disponible
  //post: deixa el servidor configurat amb el nou servei
  Serial.println("BLE init start");

  NimBLEDevice::init(BLE_DEVICE_NAME); //inicialitza el BLE amb el nom que veuran els altres dispositius
  NimBLEDevice::setMTU(247); //augmenta el MTU per enviar notificacions BLE amb missatges llargs
  g_server = NimBLEDevice::createServer(); //crea el servidor BLE
  g_server->setCallbacks(new ServerCallbacks()); //assigna les callbacks per gestionar connexions i desconnexions

  NimBLEService* service = g_server->createService(BLE_SERVICE_UUID); //crea el servei BLE amb el UUID identificador

  g_characteristic = service->createCharacteristic(
    BLE_CHARACTERISTIC_UUID, //characteristic on guardarem les dades
    NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY //permet que els clients puguin llegir i rebre
  );

  NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising(); //configuració de l'advertising BLE per a que sigui visible
  advertising->setName(BLE_DEVICE_NAME); //nom amb el que és visible
  advertising->addServiceUUID(BLE_SERVICE_UUID); //anuncia què ofereix el servei 

  advertising->start(); //iniciació advertising
}

void enviarBLEAmbSmO2(const SmO2Result& resultat) {
  // Pre: resultat ha de portar una mostra coherent i la infraestructura BLE inicialitzada correctament
  // Post: si hi ha un client connectat i la characteristic existeix, s'envia notificació BLE amb totes les dades de la mostra
  if (!g_deviceConnected || g_characteristic == nullptr) { //si no hi un client connectat i cap characteristica surt de la funció
    return;
  }

  char dada[256]; //espai reservat pel missatge, deixem marge per evitar truncaments
  char smO2Text[16]; //espai reservat per l'SmO2 

  // Si el càlcul no és vàlid, enviem "NaN" perquè el receptor pugui distingir
  // clarament que no hi ha un valor numèric fiable en aquesta mostra.
  if (resultat.valid) {
    snprintf(smO2Text, sizeof(smO2Text), "%.6f", resultat.smO2);   //Convertim l'SmO2 a text
  } else {
    snprintf(smO2Text, sizeof(smO2Text), "NaN"); //si el valor no és vàlid és NaN
  }

  //Construcció del missatge final
  snprintf(
    dada, //buffer on s'escriu el missatge
    sizeof(dada), //mida del buffer per evitar sobreescriptura 
    "RED:%.6f,IR:%.6f,SMO2:%s,VALID:%d",
    resultat.redRaw,
    resultat.irRaw,
    smO2Text,
    resultat.valid ? 1 : 0
  );
  g_characteristic->setValue(dada); //missatge carregat a la characteristic BLE
  g_characteristic->notify(); //notificació enviada al client BLE
}
