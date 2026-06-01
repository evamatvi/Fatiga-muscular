Monitor de Fatiga Muscular — NIRS + BLE
Sistema de mesura de la saturació d'oxigen muscular (SmO2) en temps real, basat en espectroscòpia de proper infraroig (NIRS). L'ESP32 adquireix les dades òptiques, calcula la SmO2 i les transmet per Bluetooth Low Energy (BLE) a una interfície d'escriptori en Python.

Descripció general
El sistema mesura la saturació d'oxigen en el múscul (SmO2) analitzant la llum reflectida als canals RED (660 nm) i IR (850 nm). A partir dels canvis d'absorbància, aplica la llei de Beer-Lambert modificada per estimar les concentracions d'oxihemoglobina (O2Hb) i desoxihemoglobina (HHb).
Les dades es visualitzen en temps real a través d'una interfície gràfica i es poden exportar a CSV.

Arquitectura del sistema
ESP32 (C++ / Arduino)
├── Adquisició  →  LED RED/IR alternats + ADC AD7172-2 via SPI
├── Processament  →  Filtre de mitjana mòbil + càlcul SmO2
└── BLE  →  Notificacions via NimBLE

    ↓  Bluetooth Low Energy

Interfície (Python / Tkinter)
├── Recepció BLE  →  Bleak (asyncio)
├── Visualització  →  Matplotlib (gràfic en temps real)
└── Exportació  →  CSV

Fitxers del projecte
FitxerDescripciómain.cppPunt d'entrada. Inicialització del sistema, tasques FreeRTOS i bucle principalble.cpp / ble.hConfiguració del servidor BLE i enviament de notificacionsprocessing.cpp / processing.hFiltratge de senyal, càlcul de SmO2 i gestió del baselineinterficie.pyInterfície gràfica d'escriptori per rebre i visualitzar les dades

Hardware

Microcontrolador: ESP32
ADC: AD7172-2 (comunicació SPI a 1 MHz, 500 SPS)
LEDs: RED (GPIO 25) i IR (GPIO 26) controlats per DAC intern
Pin DRDY: GPIO 19 (interrupció per sincronitzar l'adquisició)

Connexions SPI
SenyalPin ESP32SCLKGPIO 18MISOGPIO 19MOSIGPIO 23CSGPIO 5

Tasques FreeRTOS
El firmware corre tres tasques en paral·lel:
TascaNucliPrioritatFuncióTaskAcquisitionCore 13Llegeix l'ADC per DRDY i omple la cua de framesTaskProcessingCore 02Processa finestres de 500 ms i calcula SmO2TaskBLECore 01Envia el resultat per BLE quan n'hi ha un de nou
La comunicació entre tasques es fa amb una cua de frames òptics, un mutex per protegir el resultat de SmO2 i un semàfor binari per sincronitzar amb la interrupció DRDY.

Càlcul de SmO2

El cicle d'adquisició alterna quatre fases: RED encès → ambient RED → IR encès → ambient IR.
El senyal net de cada canal és la diferència entre la mesura amb LED encès i l'ambient.
S'aplica un filtre de mitjana mòbil per reduir el soroll.
Es calcula el canvi d'absorbància (ΔA) respecte al baseline inicial.
Es resol el sistema lineal de Beer-Lambert per obtenir ΔO2Hb i ΔHHb.
La SmO2 es calcula com O2Hb / (O2Hb + HHb) × 100.

El resultat es marca com a invàlid (NaN) si el senyal és massa feble, massa fort, o si el càlcul no és finit.

Interfície gràfica (interficie.py)

Connecta automàticament al dispositiu BLE ESP32_ADC.
Mostra la SmO2, els valors RED i IR en temps real.
Gràfic de línia amb finestra lliscant de 90 segons, colorejat per rangs:

ColorRang SmO2Verd≥ 65 % (òptim)Taronja40 – 64.99 % (normal)Vermell20 – 39.99 % (baix)Negre< 20 % (molt baix)

Exportació de la sessió a CSV amb timestamp, SmO2, nivell, RED i IR.

Dependències Python
pip install bleak matplotlib

Comunicació BLE

Nom del dispositiu: ESP32_ADC
UUID servei: definit a ble.h
UUID characteristic: 8c7a5f21-93de-4b6f-a8c2-5d31e7f4b9ac
Format del missatge: RED:<valor>,IR:<valor>,SMO2:<valor>,VALID:<0|1>


Com executar
Firmware (ESP32)

Obre el projecte amb PlatformIO o Arduino IDE.
Compila i carrega a l'ESP32.
Obre el monitor serial a 115200 baud per veure els logs.

Interfície Python
bashpython interficie.py
Prem Inicia per connectar al dispositiu BLE i començar la captura.
