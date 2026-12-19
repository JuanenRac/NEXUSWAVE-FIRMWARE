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
  <img src="https://img.shields.io/badge/Version-0.0.1-1d4ed8.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-94a3b8.svg" alt="Maturity">
</p>

---

**Stand:** Version 0.0.1 ist ein Grundgerüst. Vorhanden ist eine minimale Struktur mit ihren Tests; die unten beschriebenen Funktionen sind geplant. Nichts wurde auf echter Hardware erprobt.

## Überblick

NEXUSWAVE ist eine modulare Plattform aus Knoten, Teilsystemen und Werkzeugen, um analogen UKW-Rundfunk zu erzeugen, zu verarbeiten, zu verteilen, zu überwachen und zu steuern. Sie arbeitet mit MPX im Basisband; sie erzeugt und verstärkt kein HF-Signal.

Die Basis, die die Knoten teilen werden: MQTT-Topic-Namen, eine Prüfung, die abgelaufene oder doppelte Befehle ablehnt, und der Zustand. Sie wird zuerst auf dem PC getestet; ESP-IDF ist die vorgeschlagene Plattform für den ersten Knoten.

## Projektstatus

🟢 Fertig und geprüft · 🟡 Funktioniert mit bekannten Grenzen · 🟠 Teilweise oder ungeprüft · 🔴 Nicht vorhanden

| Bereich | Stand | Bedeutung |
|---|---|---|
| Software | 🟠 | Minimales Grundgerüst; die geplanten Funktionen fehlen. |
| Tests | 🟠 | Die Tests decken nur das Grundgerüst ab. |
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

[NEXUSWAVE-CORE](https://github.com/JuanenRac/NEXUSWAVE-CORE) · [NEXUSWAVE-API](https://github.com/JuanenRac/NEXUSWAVE-API) · [NEXUSWAVE-SDK](https://github.com/JuanenRac/NEXUSWAVE-SDK) · [NEXUSWAVE-AUDIO-DSP](https://github.com/JuanenRac/NEXUSWAVE-AUDIO-DSP) · [NEXUSWAVE-DOCS](https://github.com/JuanenRac/NEXUSWAVE-DOCS)

## Lizenz

GPL-3.0-or-later. Siehe [LICENSE](LICENSE). Lizenzen von Drittcode vor der Wiederverwendung prüfen.
