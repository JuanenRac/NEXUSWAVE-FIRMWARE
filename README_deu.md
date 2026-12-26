<!-- =============================================================================
NEXUSWAVE-FIRMWARE
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/NEXUSWAVE_BANNER.svg" alt="NEXUSWAVE-FIRMWARE banner" width="100%">
</p>

# NEXUSWAVE-FIRMWARE

<p align="center">
  <a href="README.md">English</a> |
  <a href="README_spa.md">Español</a> |
  <b>Deutsch</b> |
  <a href="README_fra.md">Français</a> |
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <a href="README_por.md">Português</a>
</p>

### Gemeinsame Embedded-Software der NEXUSWAVE-Knoten

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-0284c7.svg" alt="License">
  <img src="https://img.shields.io/badge/Version-0.0.7-1d4ed8.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-functional-94a3b8.svg" alt="Maturity">
</p>

---

**Stand:** Version 0.0.7. Bisher gibt es erste funktionierende Teile, nur mit automatischen Tests am PC erprobt; die übrigen unten beschriebenen Funktionen sind geplant. Nichts wurde auf echter Hardware erprobt.

| | |
|---|---|
| Tests | 21 (`ctest`, `unittest`) |

## Überblick

NEXUSWAVE ist eine modulare Plattform aus Knoten, Teilsystemen und Werkzeugen, um analogen UKW-Rundfunk zu erzeugen, zu verarbeiten, zu verteilen, zu überwachen und zu steuern. Sie arbeitet mit MPX im Basisband; sie erzeugt und verstärkt kein HF-Signal.

Die Basis, die die Knoten teilen werden: MQTT-Topic-Namen, eine Prüfung, die abgelaufene oder doppelte Befehle ablehnt, und der Zustand. Sie wird zuerst auf dem PC getestet; ESP-IDF ist die vorgeschlagene Plattform für den ersten Knoten. Heute hat der portable Kern, nur mit Tests am PC erprobt: den Topic-Bilder, die Abwehr abgelaufener oder wiederholter Befehle, den Gesundheitszustand und ein Modell der Startfolge und des Watchdogs, das weder Timer noch Reset-Leitung nutzt. Außerdem enthält es die gemeinsame Basis, die die Knoten kopieren: Einstellungen in zwei geprüften Kopien, Identität und Zustand sowie signierte Aktualisierungen (als direktes Paket oder aus GitHub-Releases, beide standardmäßig aus) mit Rücksprung, dazu die ESP-IDF-Seite; nichts davon lief auf einer Platine. Die Basis lässt einen Knoten außerdem Alarme auslösen und, standardmäßig aus, seine Messwerte über MQTT veröffentlichen, zeigt die Messwerte in einem Webpanel mit einer Warnung, wenn sie simuliert sind, und speichert die Einstellungen für Netzwerk-Audio, ab Werk leer. Am PC und an einem simulierten Knoten gegen einen echten Broker erprobt, nicht auf einer Platine. Ein Knoten mit Simulation lässt den angemeldeten Administrator sie im Webpanel ein- und ausschalten. Außerdem gibt es die Einstellungen eines Knotens, der einen Sender steuert: die Leistungssteuerung, ab Werk aus, und die Höchstleistung, nicht gesetzt. Dieses Web-Panel gruppiert die Einstellungen nach Bereichen, mit Namen in acht Sprachen und einer Auswahlliste für alles, was ein- oder ausgeschaltet wird; ein Knoten kann eigene Funktionen anbieten, die eine angemeldete Sitzung schaltet, und eine, die eine Warnung auf Sendung bringt, wird erst nach einer Bestätigung geschaltet. Außerdem speichert es die Einstellungen eines Leistungszeitplans für einen Senderknoten, ab Werk ausgeschaltet. Am PC erprobt, nicht auf einer Platine.

## Projektstatus

🟢 Fertig und geprüft · 🟡 Funktioniert mit bekannten Grenzen · 🟠 Teilweise oder ungeprüft · 🔴 Nicht vorhanden

| Bereich | Stand | Bedeutung |
|---|---|---|
| Software | 🟠 | Teilweise geschrieben: die ersten Teile sind da; die übrigen geplanten Funktionen fehlen. |
| Tests | 🟠 | Automatische Tests am PC mit erfundenen Daten; keine echten Geräte. |
| Hardware | 🔴 | Nichts lief auf echter Hardware. |
| Dokumentation | 🟠 | Acht README und erste Notizen; wächst mit dem Code. |

## Geplanter Umfang

- Hardwareunabhängiger C++17-Kern mit PC-Tests
- Befehlsprüfung mit Ablaufzeit und Duplikaterkennung
- Gemeinsame Basis, von der jeder ESP-IDF-Knoten eine festgelegte Kopie nimmt

## Architektur

<p align="center">
  <img src="images/architecture.svg" alt="NEXUSWAVE-FIRMWARE - Architektur" width="100%">
</p>

Hauptbestandteile: Topic builder, Command guard, Health state.

## Aufbau des Repositorys

<p align="center">
  <img src="images/repository-structure.svg" alt="NEXUSWAVE-FIRMWARE - Aufbau des Repositorys" width="100%">
</p>

## Erste Schritte

Repository klonen, dann Prüfung und Tests ausführen (Python 3.11 oder neuer; die übrigen Werkzeuge hängen von der Sprache des Repositorys ab):

```bash
git clone https://github.com/JuanenRac/NEXUSWAVE-FIRMWARE.git
cd NEXUSWAVE-FIRMWARE
python tools/nexuswave_ci_validate.py
python tools/nexuswave_project_tool.py build-test .
```

## Grundregeln

- Nichts hier ist auf echter Hardware validiert; Ergebnisse stammen aus Dokumenten, Tests oder Simulatoren.
- Kritische Schutzfunktionen sind physisch oder in einer unabhängigen Steuerung; keine Rolle und kein Befehl setzt sie außer Kraft, und jeder Knoten bleibt eigenständig.
- Am Prüfstand mit Kunstlast oder ohne HF-Stufe arbeiten und die Gesetze des Landes einhalten.

## Verwandte Repositorys

**NEXUSWAVE** besteht aus unabhängigen Repositorys. Jedes hat seine eigene Version, eigene Tests und ein eigenes README; das ist die ganze Familie:

* **[NEXUSWAVE-DOCS](https://github.com/JuanenRac/NEXUSWAVE-DOCS)** - Dokumentation, Marke und README-Generator von NEXUSWAVE
* **[NEXUSWAVE-CORE](https://github.com/JuanenRac/NEXUSWAVE-CORE)** - Gemeinsame Verträge, Modelle und Schemata von NEXUSWAVE
* **[NEXUSWAVE-API](https://github.com/JuanenRac/NEXUSWAVE-API)** - Versionierter HTTP-, WebSocket- und MQTT-Vertrag von NEXUSWAVE
* **[NEXUSWAVE-SDK](https://github.com/JuanenRac/NEXUSWAVE-SDK)** - Client-Bibliotheken der NEXUSWAVE-API
* **[NEXUSWAVE-TEST](https://github.com/JuanenRac/NEXUSWAVE-TEST)** - Simulatoren, Konformitätsvektoren und Prüfstände von NEXUSWAVE
* **[NEXUSWAVE-AUDIO-DSP](https://github.com/JuanenRac/NEXUSWAVE-AUDIO-DSP)** - Wiederverwendbare DSP-Algorithmen sowie MPX- und RDS-Engine
* **NEXUSWAVE-FIRMWARE** (dieses Repository) - Gemeinsame Embedded-Software der NEXUSWAVE-Knoten
* **[NEXUSWAVE-NODE-IP-MPX](https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX)** - IP-Audio zu Stereo-MPX und RDS
* **[NEXUSWAVE-NODE-RDS](https://github.com/JuanenRac/NEXUSWAVE-NODE-RDS)** - Knoten für die RDS-Erzeugung
* **[NEXUSWAVE-NODE-AUDIO-PROCESSOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-AUDIO-PROCESSOR)** - Knoten für Audioverarbeitung und Quellenredundanz
* **[NEXUSWAVE-NODE-MONITOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-MONITOR)** - Monitor und Analysator für Audio, MPX und RDS
* **[NEXUSWAVE-NODE-TRANSMITTER-CONTROL](https://github.com/JuanenRac/NEXUSWAVE-NODE-TRANSMITTER-CONTROL)** - Telemetrie, Alarme und autorisierte Steuerung von Sendern
* **[NEXUSWAVE-SERVER](https://github.com/JuanenRac/NEXUSWAVE-SERVER)** - API-Server von NEXUSWAVE
* **[NEXUSWAVE-NETWORK](https://github.com/JuanenRac/NEXUSWAVE-NETWORK)** - Transport, Erkennung und sichere Kommunikation
* **[NEXUSWAVE-MONITORING](https://github.com/JuanenRac/NEXUSWAVE-MONITORING)** - Telemetrie- und Alarmdienst des Servers
* **[NEXUSWAVE-UI](https://github.com/JuanenRac/NEXUSWAVE-UI)** - Gemeinsame Web-Komponenten und Designregeln
* **[NEXUSWAVE-STUDIO](https://github.com/JuanenRac/NEXUSWAVE-STUDIO)** - Webkonsole von NEXUSWAVE
* **[NEXUSWAVE-HMI-LOCAL](https://github.com/JuanenRac/NEXUSWAVE-HMI-LOCAL)** - Lokaler Touchscreen zur Bedienung
* **[NEXUSWAVE-HMI-NETWORK](https://github.com/JuanenRac/NEXUSWAVE-HMI-NETWORK)** - Ein eigenständiges Bedienpult für Werkbank oder Wand: ein 10,1-Zoll-Touchbildschirm mit ESP32-P4, der für sich allein arbeitet und den Server über Ethernet oder WLAN erreicht
* **[NEXUSWAVE-HARDWARE](https://github.com/JuanenRac/NEXUSWAVE-HARDWARE)** - Elektronik, Mechanik und analoge MPX-Kette
* **[NEXUSWAVE-TOOLS](https://github.com/JuanenRac/NEXUSWAVE-TOOLS)** - Werkzeuge für Test, Diagnose und Wartung
* **[NEXUSWAVE-UPDATER](https://github.com/JuanenRac/NEXUSWAVE-UPDATER)** - Installiert und aktualisiert NEXUSWAVE auf einem Rechner
* **[NEXUSWAVE-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-ANDROID)** - Fernbedienung und Überwachung auf Android
* **[NEXUSWAVE-IOS](https://github.com/JuanenRac/NEXUSWAVE-IOS)** - Fernbedienung und Überwachung auf dem iPhone
* **[NEXUSWAVE-WATCH-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-WATCH-ANDROID)** - Zustand und Alarme auf einer Wear-OS-Uhr

## 👤 Autor

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## Lizenz

GPL-3.0-or-later. Siehe [LICENSE](LICENSE). Lizenzen von Drittcode vor der Wiederverwendung prüfen.
