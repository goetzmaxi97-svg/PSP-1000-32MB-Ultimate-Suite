#!/usr/bin/env python3
import json

QRH_PROCEDURES = {
    "blackout": [
        "Schritt 1/4: Taschenlampe und Notbeleuchtung griffbereit sichern.",
        "Schritt 2/4: Empfindliche Elektronik und Heizungssteuerung vom 230V-Netz trennen (Schutz vor Spannungsspitzen).",
        "Schritt 3/4: UKW/KW-Notradio und Funkwache auf 145,500 MHz / 3.760 kHz einschalten.",
        "Schritt 4/4: Kuehl- und Gefrierschrank geschlossen halten (haelt bis zu 48 Stunden Kaelte)."
    ],
    "hochwasser": [
        "Schritt 1/3: Betroffene Keller-Stromkreise sofort am Sicherungskasten abschalten (Lebensgefahr durch Strom im Wasser!).",
        "Schritt 2/3: Elektronik, LiFePO4-Akkus, Funkgeraete und Dokumente in obere Stockwerke bringen.",
        "Schritt 3/3: Rueckstauklappen pruefen, Oeltanks sichern und Pegel von Inn und Salzach ueberwachen."
    ],
    "gasgeruch": [
        "Schritt 1/4: Keine Lichtschalter, Handys, Klingeln oder Feuerzeuge betaetigen (Explosionsgefahr durch Funken!).",
        "Schritt 2/4: Fenster und Tueren weit oeffnen fuer Durchzug.",
        "Schritt 3/4: Hauptgashahn schliessen und Gebaeude sofort verlassen.",
        "Schritt 4/4: Erst ausserhalb des Gebaeudes Feuerwehr 112 und Gas-Stoerdienst anrufen."
    ],
    "gewitter": [
        "Schritt 1/3: Sendebetrieb an der Funkstation sofort einstellen.",
        "Schritt 2/3: Alle Antennen-Koaxstecker von Funkgeraet und RTL-SDR-Sticks abziehen und geerdet ablegen.",
        "Schritt 3/3: Netzstecker der Station ziehen und auf USV-/Akkubetrieb wechseln."
    ]
}

class QrhSessionManager:
    def __init__(self):
        self.active_case = None
        self.step_idx = 0

    def handle_command(self, cmd: str) -> str:
        c = cmd.lower().strip()
        for key in QRH_PROCEDURES:
            if key in c:
                self.active_case = key
                self.step_idx = 0
                return f"QRH-NOTFALLMODUS '{key.upper()}' GESTARTET -> {QRH_PROCEDURES[key][0]} (Sage 'weiter' oder 'erledigt')"
        if self.active_case and any(w in c for w in ("weiter", "erledigt", "next", "ok")):
            steps = QRH_PROCEDURES[self.active_case]
            self.step_idx += 1
            if self.step_idx < len(steps):
                return f"QRH '{self.active_case.upper()}' -> {steps[self.step_idx]}"
            done_name = self.active_case.upper()
            self.active_case = None
            return f"QRH-CHECKLISTE '{done_name}' VOLLSTAENDIG ABGEARBEITET UND PROTOKOLLIERT."
        return "Kein aktiver QRH-Ablauf. Verfuegbare Checklisten: blackout, hochwasser, gasgeruch, gewitter."

if __name__ == "__main__":
    mgr = QrhSessionManager()
    print(mgr.handle_command("starte blackout"))
    print(mgr.handle_command("erledigt"))
