#pragma once

#include "shared_types.h"

// Interfície pública del mòdul BLE. Crea el servidor BLE a l'ESP32 i pública l'últim resultat d'SmO2 amb una characteristic de lectura/notificació.
constexpr const char* BLE_DEVICE_NAME = "ESP32_ADC"; //Nom amb què l'ESP32 apareix durant l'escaneig BLE
constexpr const char* BLE_SERVICE_UUID = "191bb640-16f1-4dc1-b7f3-6e2a94c85d71"; //UUID del servei BLE principal ofert pel dispositiu.
constexpr const char* BLE_CHARACTERISTIC_UUID = "8c7a5f21-93de-4b6f-a8c2-5d31e7f4b9ac"; //UUID de la característica on s'escriu el payload de cada mostra

//Pre: la pila BLE de l'ESP32 ha d'estar disponible
//Post: deixa el servidor configurat amb el nou servei
void setupBLE();

// Pre: resultat ha de portar una mostra coherent i la infraestructura BLE inicialitzada correctament
// Post: si hi ha un client connectat i la characteristic existeix, s'envia notificació BLE amb totes les dades de la mostra
void enviarBLEAmbSmO2(const SmO2Result& resultat); //li passem per paràmetre el struct que guarda els valors de la funció
