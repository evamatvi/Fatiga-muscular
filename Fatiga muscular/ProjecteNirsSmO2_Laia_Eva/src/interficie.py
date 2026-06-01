import asyncio
import csv
import math
import threading
import time
from datetime import datetime
from pathlib import Path
from queue import Empty, Queue

import tkinter as tk
from tkinter import filedialog, messagebox, ttk

import matplotlib

matplotlib.use("TkAgg")  #fem que matplotlib funcioni amb tkinter
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg
from matplotlib.figure import Figure
from matplotlib.lines import Line2D
from bleak import BleakClient, BleakScanner

#Constants del programa
DEVICE_NAME = "ESP32_ADC"  #nom del dispositiu BLE
CHARACTERISTIC_UUID = "8c7a5f21-93de-4b6f-a8c2-5d31e7f4b9ac"  #UUID BLE
REAL_DATA_CSV = "dades_smo2_reals.csv"  #nom del fitxer CSV per defecte

#Llindars de SmO2
SMO2_OPTIM = 65.0
SMO2_NORMAL = 40.0
SMO2_BAIX = 20.0
PLOT_WINDOW_SECONDS = 90.0  # finestra de temps visible (eix X)
UI_POLL_MS = 500  # cada quants ms es revisa la cua


def parse_ble_payload(data: bytes):
    #Pre: data ha de ser el payload rebut per BLE
    #Post: retorna un diccionari amb RED, IR i SmO2
    #El BLE actual envia un text tipus:
    #RED:...,IR:...,SMO2:...,VALID:...
    text = data.decode("utf-8", errors="ignore").strip()  #passem bytes a text i eliminem espais
    if not text:
        raise ValueError("Notificacio buida")

    fields = {}  #diccionari on anem guardant els camps parsejats
    for chunk in text.split(","):  #separa els camps tipus KEY:VALUE
        if ":" not in chunk:  #si el camp no té format clau:valor
            continue

        key, value = chunk.split(":", 1)  #separa clau i valor només al primer :
        key = key.strip().upper()  #neteja espais i posa la clau en majúscules
        value = value.strip()  #neteja espais del valor

        if key not in {"RED", "IR", "SMO2"}:
            continue  # ignora camps que no fem servir a la interfície

        if value.lower() == "nan":
            fields[key] = math.nan  # el guardem com a NaN numèric
            continue

        try:
            fields[key] = float(value)  # conversió a float si es pot
        except ValueError:  # si falla
            continue  # ignora aquest camp

    smo2 = fields.get("SMO2", math.nan)  # agafa la SmO2 que envia el BLE

    return {
        "red": fields.get("RED", math.nan),  # retorna RED o nan si no existeix
        "ir": fields.get("IR", math.nan),  # retorna IR o nan si no existeix
        "smo2": smo2,  # retorna SmO2
    }


class SmO2MonitorApp:
    def __init__(self, root):
        # Pre: root ha de ser una finestra tkinter vàlida
        # Post: deixa la interfície preparada per rebre dades BLE i dibuixar-les
        self.root = root  # guarda la finestra principal
        self.root.title("Monitor SmO2 - BLE") # títol de la finestra
        self.root.geometry("1180x720") #mida inicial de la finestra

        self.running = False #indica si la captura BLE està activa
        self.worker_thread = None #fil que llegirà dades
        self.session_start = None #instant d'inici de la sessió
        self.measurement_queue = Queue() #cua entre el fil BLE i la interfície
        self.last_error_message = None #guarda l'últim missatge d'error mostrat

        self.times = [] #llista del temps de cada mesura
        self.smo2_values = [] #llista de valors SmO2
        self.csv_rows = [] #llista de files que guardem al CSV

        #Variables tkinter que guarden el text visible a la interfície
        self.current_smo2_var = tk.StringVar(value="-- %") #text de la SmO2
        self.smo2_level_var = tk.StringVar(value="--") #text del nivell de SmO2
        self.red_var = tk.StringVar(value="--") #text del valor RED
        self.ir_var = tk.StringVar(value="--") #text del valor IR
        self.last_update_var = tk.StringVar(value="--")#text de l'última actualització

        self.build_ui() #construeix els elements gràfics de la interfície
        self.poll_measurements() #bucle periòdic per mirar si han arribat dades noves
        self.root.protocol("WM_DELETE_WINDOW", self.on_close) #defineix què passa en tancar la finestra

    def build_ui(self):
        # Pre: la finestra principal i les variables de la interfície ja han d'existir
        # Post: crea i col·loca tots els elements gràfics de la interfície
        outer = ttk.Frame(self.root, padding=12)  # contenidor principal de tota la finestra
        outer.pack(fill=tk.BOTH, expand=True)  # ocupa tot l'espai disponible

        controls = ttk.LabelFrame(outer, text="Control", padding=10)  # marc amb els botons de control
        controls.pack(fill=tk.X, pady=(0, 10))  # col·loca els controls a la part superior

        self.start_button = ttk.Button(controls, text="Inicia", command=self.start_acquisition)  #botó per iniciar l'adquisició
        self.start_button.grid(row=0, column=0, padx=4, pady=4, sticky="ew")  #col·loca el botó a la graella omplint en amplada

        self.stop_button = ttk.Button(controls, text="Atura", command=self.stop_acquisition)  #botó per aturar l'adquisició
        self.stop_button.grid(row=0, column=1, padx=4, pady=4, sticky="ew")  #col·loca el botó a la graella omplint en amplada

        self.clear_button = ttk.Button(controls, text="Neteja", command=self.clear_session)  #botó per netejar la sessió
        self.clear_button.grid(row=0, column=2, padx=4, pady=4, sticky="ew") #col·loca el botó a la graella omplint en amplada

        self.export_button = ttk.Button(controls, text="Exporta CSV", command=self.export_csv)  #botó per exportar dades a CSV
        self.export_button.grid(row=0, column=3, padx=4, pady=4, sticky="ew")  #col·loca el botó a la graella omplint en amplada

        for column in range(4):
            controls.columnconfigure(column, weight=1)  # reparteix l'espai dels botons

        body = ttk.Frame(outer)  # zona central amb gràfic i mètriques
        body.pack(fill=tk.BOTH, expand=True)  # ocupa la resta de la finestra

        left = ttk.Frame(body)  # panell esquerre on anirà el gràfic
        left.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=(0, 10))  # s'estén ocupant la major part de l'espai

        right = ttk.Frame(body, width=270)  #panell dret amb els valors en viu
        right.pack(side=tk.RIGHT, fill=tk.Y)  #queda fixat a la dreta

        self.figure = Figure(figsize=(8, 5), dpi=100)  #crea la figura de matplotlib
        self.ax = self.figure.add_subplot(111)  #afegeix un únic eix al gràfic
        self.canvas = FigureCanvasTkAgg(self.figure, master=left)  #integra la figura dins de tkinter
        self.canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)  #fa visible el canvas al panell esquerre

        self.line_smo2, = self.ax.plot([], [], linewidth=2, label="SmO2 (%)")  #línia de la SmO2
        self.smo2_segment_lines = []  #guarda els trams pintats de la línia
        self.configure_plot()  #configura l'aspecte inicial del gràfic

        metrics = ttk.LabelFrame(right, text="Valors en viu", padding=10)  # marc per mostrar les dades actuals
        metrics.pack(fill=tk.X)  # ocupa l'amplada del panell dret

        self.metric_row(metrics, 0, "SmO2", self.current_smo2_var)  #mostra la SmO2
        self.metric_row(metrics, 1, "Nivell", self.smo2_level_var)  #mostra el nivell de SmO2
        self.metric_row(metrics, 2, "RED", self.red_var)  #mostra el valor RED
        self.metric_row(metrics, 3, "IR", self.ir_var)  #mostra el valor IR
        self.metric_row(metrics, 4, "Última actualització", self.last_update_var)  # mostra l'hora de l'última dada

    def metric_row(self, parent, row, label, variable):
        # Pre: parent ha de ser un contenidor tkinter vàlid i variable una StringVar
        # Post: crea una fila amb el nom del camp i el seu valor associat
        ttk.Label(parent, text=f"{label}:").grid(row=row, column=0, sticky="w", padx=(0, 8), pady=4)  # nom del camp
        ttk.Label(parent, textvariable=variable).grid(row=row, column=1, sticky="e", pady=4)  # valor del camp
        parent.columnconfigure(1, weight=1)  # fa que la columna del valor ocupi l'espai disponible

    def configure_plot(self):
        # Pre: la figura matplotlib ja ha d'estar creada
        # Post: deixa el gràfic net i preparat per començar una sessió nova
        self.ax.clear()  # esborra qualsevol dibuix anterior
        self.ax.set_ylim(0, 100)  # fixa el rang vertical entre 0 i 100
        self.ax.set_xlim(0, PLOT_WINDOW_SECONDS)  # fixa la finestra inicial de temps
        self.ax.set_title("Monitoritzacio en temps real")  # títol del gràfic
        self.ax.set_xlabel("Temps (s)")  # etiqueta de l'eix X
        self.ax.set_ylabel("Saturacio d'oxigen")  # etiqueta de l'eix Y
        self.ax.grid(True)  # activa la graella del gràfic
        self.line_smo2, = self.ax.plot([], [], linewidth=2, label="SmO2 (%)")  # línia principal
        self.smo2_segment_lines = []  # neteja els trams antics de la línia
        legend_handles = [  # elements que sortiran a la llegenda
            Line2D([0], [0], color="green", linewidth=2, label=f"Òptim (>= {SMO2_OPTIM:.0f} %)"),
            Line2D([0], [0], color="orange", linewidth=2, label=f"Normal ({SMO2_NORMAL:.0f} - {SMO2_OPTIM - 0.01:.0f} %)"),
            Line2D([0], [0], color="red", linewidth=2, label=f"Baix ({SMO2_BAIX:.0f} - {SMO2_NORMAL - 0.01:.0f} %)"),
            Line2D([0], [0], color="black", linewidth=2, label=f"Molt baix (< {SMO2_BAIX:.0f} %)"),
        ]
        self.ax.legend(handles=legend_handles, loc="upper right")  # mostra la llegenda
        self.canvas.draw_idle()  # redibuixa el canvas sense bloquejar

    def start_acquisition(self):
        # Pre: la interfície ha d'estar creada i preparada per començar una sessió nova
        # Post: si no hi havia captura activa, arrenca el fil BLE
        if self.running:
            messagebox.showinfo("Info", "Ja hi ha una adquisició en marxa")  # avisa si ja estava funcionant
            return  # no torna a arrencar una captura nova

        self.clear_session(reset_only=True)  # neteja la sessió anterior però sense preguntar
        self.running = True  # marca que la captura està activa
        self.worker_thread = threading.Thread(target=self.ble_thread_entry, daemon=True)  # fil BLE separat de la UI
        self.worker_thread.start()  # arrenca el fil que gestionarà el BLE

    def stop_acquisition(self):
        # Pre: pot haver-hi una adquisició en marxa
        # Post: demana aturar el bucle BLE
        self.running = False  # fa que el bucle BLE es vagi aturant

    def clear_session(self, reset_only=False):
        # Pre: la sessió actual pot tenir dades i fins i tot una captura activa
        # Post: deixa la sessió buida i la interfície reiniciada
        # neteja gràfic, valors i dades guardades de la sessió
        if self.running and not reset_only:
            if not messagebox.askyesno("Netejar", "Hi ha una adquisició en marxa. La vols aturar i netejar?"):
                return  # si l'usuari no vol, no es neteja res
            self.stop_acquisition()  # si accepta, primer aturem la captura

        self.session_start = None  # esborra l'instant d'inici de la sessió
        self.times.clear()  # esborra la llista de temps
        self.smo2_values.clear()  # esborra els valors SmO2
        self.csv_rows.clear()  # esborra les files guardades pel CSV

        self.current_smo2_var.set("-- %")  # reinicia el text de la SmO2
        self.smo2_level_var.set("--")  # reinicia el nivell de SmO2
        self.red_var.set("--")  # reinicia el valor RED
        self.ir_var.set("--")  # reinicia el valor IR
        self.last_update_var.set("--")  # reinicia l'hora de l'última actualització
        self.configure_plot()  # deixa el gràfic net

    def export_csv(self):
        # Pre: hi pot haver dades guardades a self.csv_rows
        # Post: si l'usuari tria ruta vàlida, exporta la sessió a CSV
        path = filedialog.asksaveasfilename(  # demana a quin fitxer es vol exportar
            title="Exporta sessió a CSV",
            defaultextension=".csv",
            filetypes=[("CSV", "*.csv")],
            initialfile=REAL_DATA_CSV,
        )
        if not path:
            return  # si es cancel·la, no s'exporta res

        try:
            with Path(path).open("w", newline="", encoding="utf-8") as file:
                writer = csv.writer(file)  # crea l'escriptor CSV
                writer.writerow(["timestamp", "smo2", "nivell", "red", "ir"])  # capçalera
                writer.writerows(self.csv_rows)  # escriu totes les files guardades
            messagebox.showinfo("Exportacio correcta", f"Fitxer desat a:\n{path}")  # confirma que ha anat bé
        except Exception as error:
            messagebox.showerror("Error exportant CSV", str(error))  # mostra l'error si falla

    def add_measurement(self, measurement):
        # Pre: measurement ha de contenir una nova mostra ja parsejada
        # Post: afegeix la mostra i actualitza valors, gràfic i CSV intern
        now = datetime.now()  # agafa l'hora actual
        self.last_error_message = None  # reinicia l'últim error quan arriba una mesura bona
        if self.session_start is None:
            self.session_start = time.perf_counter()  # aquí comencem a comptar el temps de la sessió

        elapsed_seconds = time.perf_counter() - self.session_start  # temps transcorregut des de l'inici
        self.times.append(elapsed_seconds)  # guarda el temps d'aquesta mostra
        self.smo2_values.append(measurement["smo2"])  # guarda la SmO2

        while self.times and self.times[0] < elapsed_seconds - PLOT_WINDOW_SECONDS:
            self.times.pop(0)  # finestra lliscant: elimina punts massa antics
            self.smo2_values.pop(0)

        self.csv_rows.append(
            (
                now.isoformat(timespec="seconds"),  # moment de la mesura
                measurement["smo2"],  # SmO2
                self.level_name(measurement["smo2"]),  # nivell
                measurement["red"],  # valor RED
                measurement["ir"],  # valor IR
            )
        )

        self.current_smo2_var.set(self.format_percent(measurement["smo2"]))  # valor actual
        self.smo2_level_var.set(self.level_label(measurement["smo2"]))  # nivell actual
        self.red_var.set(self.format_value(measurement["red"]))  # actualitza el text de RED
        self.ir_var.set(self.format_value(measurement["ir"]))  # actualitza el text de IR
        self.last_update_var.set(now.strftime("%H:%M:%S"))  # actualitza l'hora de l'última mostra
        self.update_plot()  # redibuixa el gràfic amb la nova mostra

    def update_plot(self):
        # Pre: les llistes de temps i valors poden estar buides o tenir la sessió actual
        # Post: actualitza el gràfic amb la sessió visible actual
        # redibuixa la sessió actual al gràfic
        if not self.times:
            self.line_smo2.set_data([], [])  # buida la línia
            for line in self.smo2_segment_lines:
                line.remove()  # esborra trams antics
            self.smo2_segment_lines = []
            self.ax.set_xlim(0, PLOT_WINDOW_SECONDS)  # torna a la finestra inicial
            self.canvas.draw_idle()  # redibuixa el canvas
            return

        self.line_smo2.set_data([], [])  # la SmO2 es dibuixa per trams

        for line in self.smo2_segment_lines:
            line.remove()
        self.smo2_segment_lines = []  # neteja tots els trams dibuixats abans

        if len(self.times) == 1:
            self.line_smo2.set_data(self.times, self.smo2_values)  # si només hi ha un punt, encara no hi ha trams
            self.line_smo2.set_color(self.line_color(self.smo2_values[0]))  # pinta el punt segons el seu rang
        else:
            for i in range(len(self.times) - 1):
                y0 = self.smo2_values[i]  # valor inicial del tram
                y1 = self.smo2_values[i + 1]  # valor final del tram
                if math.isnan(y0) or math.isnan(y1):
                    continue  # si un dels dos punts és NaN, aquest tram no es pinta

                segment_line, = self.ax.plot(
                    [self.times[i], self.times[i + 1]],
                    [y0, y1],
                    color=self.line_color(y1),  # el color del tram depèn del valor on arriba
                    linewidth=2,
                )
                self.smo2_segment_lines.append(segment_line)  # guarda el tram per poder-lo esborrar després

        x_max = max(PLOT_WINDOW_SECONDS, self.times[-1])  # límit dret visible
        x_min = max(0.0, x_max - PLOT_WINDOW_SECONDS)  # finestra temporal visible
        self.ax.set_xlim(x_min, x_max)  # actualitza la finestra de temps
        self.canvas.draw_idle()  # redibuixa el canvas

    def line_color(self, value):
        # Pre: value ha de ser un valor numèric o NaN
        # Post: retorna el color segons el rang de SmO2
        if math.isnan(value):
            return "gray"  # si no hi ha dada vàlida, pinta gris
        if value >= SMO2_OPTIM:
            return "green"  # rang òptim
        if value >= SMO2_NORMAL:
            return "orange"  # rang normal
        if value >= SMO2_BAIX:
            return "red"  # rang baix
        return "black"  # cas més baix

    def level_name(self, value):
        # Pre: value ha de ser numèric o NaN
        # Post: retorna el nom del nivell de SmO2
        if math.isnan(value):
            return "--"
        if value >= SMO2_OPTIM:
            return "Òptim"
        if value >= SMO2_NORMAL:
            return "Normal"
        if value >= SMO2_BAIX:
            return "Baix"
        return "Molt baix"

    def level_label(self, value):
        # Pre: value ha de ser numèric o NaN
        # Post: retorna el nom del nivell amb el rang corresponent
        name = self.level_name(value)
        if name == "Òptim":
            return f"Òptim (>= {SMO2_OPTIM:.0f} %)"
        if name == "Normal":
            return f"Normal ({SMO2_NORMAL:.0f}-{SMO2_OPTIM:.0f} %)"
        if name == "Baix":
            return f"Baix ({SMO2_BAIX:.0f}-{SMO2_NORMAL:.0f} %)"
        if name == "Molt baix":
            return f"Molt baix (< {SMO2_BAIX:.0f} %)"
        return "--"

    def format_value(self, value):
        # Pre: value ha de ser numèric o NaN
        # Post: retorna el text del valor per mostrar a la interfície
        if math.isnan(value):
            return "--"  # si no hi ha valor vàlid, mostra guions
        return f"{value:.2f}"  # mostra el valor amb dos decimals

    def format_percent(self, value):
        # Pre: value ha de ser numèric o NaN
        # Post: retorna el text del percentatge per mostrar a la interfície
        if math.isnan(value):
            return "-- %"  # si no hi ha valor vàlid, mostra guions
        return f"{value:.2f} %"  # mostra el valor com a percentatge

    def poll_measurements(self):
        # Pre: la cua de mesures ha d'existir
        # Post: processa tot el que hagi arribat i torna a programar-se
        try:
            while True:
                event_type, payload = self.measurement_queue.get_nowait()  # llegeix sense bloquejar la UI
                if event_type == "measurement":
                    self.add_measurement(payload)
                elif event_type == "error":
                    error_text = str(payload)  #converteix l'error a text
                    if error_text != self.last_error_message:
                        self.last_error_message = error_text  #  l'últim error mostrat
                        messagebox.showwarning("Avis", error_text)
        except Empty:
            pass  #si la cua és buida, no passa res

        self.root.after(UI_POLL_MS, self.poll_measurements)  # torna a comprovar-ho al cap d'una estona

    async def run_ble(self):
        #Pre: el dispositiu BLE ha d'estar disponible i self.running controlar la captura
        #Post: mentre la captura estigui activa, rep notificacions BLE i les envia a la cua
        device = await BleakScanner.find_device_by_name(DEVICE_NAME)  #busca l'ESP32 pel nom
        if device is None:
            raise RuntimeError(f"No s'ha trobat el dispositiu BLE {DEVICE_NAME}")

        async with BleakClient(device) as client:
            def notification_handler(sender, data):
                #Pre: sender i data provenen d'una notificació BLE
                #Post: envia la mostra parsejada a la cua o informa de l'error
                del sender  #aquí no ens cal qui ha enviat la notificació
                try:
                    measurement = parse_ble_payload(data)
                    self.measurement_queue.put(("measurement", measurement))  #passem la dada al fil principal
                except Exception as error:
                    self.measurement_queue.put(("error", f"Error parsejant BLE: {error}"))

            await client.start_notify(CHARACTERISTIC_UUID, notification_handler)  # comença a escoltar notificacions
            try:
                while self.running:
                    await asyncio.sleep(0.2)  #manté viu el bucle mentre s'estigui adquirint
            finally:
                await client.stop_notify(CHARACTERISTIC_UUID)  #deixa d'escoltar notificacions en sortir

    def ble_thread_entry(self):
        #Pre: s'executa dins del fil de treball BLE
        #Post: manté la connexió BLE mentre calgui o fins que hi hagi una aturada
        #aquest fil executa la part BLE per no bloquejar la interfície
        while self.running:
            try:
                asyncio.run(self.run_ble())  #executa el bucle async BLE dins del fil
                break  #si acaba bé, surt del bucle
            except Exception as error:
                self.measurement_queue.put(("error", f"Error BLE: {error}"))  #envia l'error a la cua
                if not self.running:
                    break  #si ja s'ha demanat aturar, surt
                time.sleep(2.0)  #si falla, espera una mica abans de reintentar
        self.running = False  #assegura que l'estat final sigui aturat

    def on_close(self):
        #Pre: la finestra està a punt de tancar-se
        #Post: demana aturar la captura i tanca la finestra
        self.running = False  # demana aturar l'adquisició
        self.root.after(150, self.root.destroy)  # petit marge abans de tancar


def main():
    #Pre: tkinter ha d'estar disponible al sistema
    #Post: crea la finestra principal i arrenca la interfície
    root = tk.Tk()  # crea la finestra principal
    SmO2MonitorApp(root)  # crea l'aplicació principal
    root.mainloop()  #entra al bucle principal de tkinter


if __name__ == "__main__":
    main()
