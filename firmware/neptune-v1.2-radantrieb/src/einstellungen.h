// Werte des mechanischen Aufbaus
#pragma once
#include <stdint.h>

// Schritte je mm bei 1/16-Mikroschritt und 200 Schritten je Umdrehung.
// Es sind dieselben Werte wie beim Neptune 2, weil Riemen und Spindel gleich sind.
const int32_t SEITE_SCHRITTE_JE_MM = 80;   // GT2-Riemenscheibe mit 20 Zähnen: 40 mm je Umdrehung
const int32_t HOEHE_SCHRITTE_JE_MM = 400;  // Spindel T8 mit 8 mm Steigung

// Verfahrwege ab Null in Mikrometern (aus der Konstruktion)
const int32_t SEITE_WEG_UM = 27000;  // je Bolzen, Null = Kappen berühren sich
const int32_t HOEHE_WEG_UM = 71000;  // Null = Messkopf ganz unten

// Geschwindigkeit (Schritte/s, höchstens 9000) und Beschleunigung (Schritte/s²)
const uint16_t SEITE_TEMPO = 1200;   // 15 mm/s
const uint16_t SEITE_BESCHL = 8000;
const uint16_t HOEHE_TEMPO = 2400;   // 6 mm/s
const uint16_t HOEHE_BESCHL = 20000;

// Radantrieb: Rolle 40 mm, 3200 Schritte je Umdrehung, also rund 25,5 Schritte je mm Felgenumfang
const int32_t RAD_JE_MM = 25;
const uint16_t RAD_TEMPO = 2400;          // rund 94 mm/s an der Felge
const uint16_t RAD_BESCHL = 4000;
const int32_t RAD_MIN = 40000, RAD_MAX = 66000;  // glaubhafte Schritte je Radumdrehung
const uint16_t RAD_RUHE_MS = 400;         // Pause, bis das Rad nicht mehr schwingt

// "Anfahren" hält so weit vor der Marke
const int32_t VORHALT_UM = 1000;

// Antasten mit den Endschaltern
const uint16_t TAST_TEMPO = 320;         // 4 mm/s
const int32_t TAST_LUFT_UM = 2000;       // so weit öffnen die Bolzen zwischen zwei Punkten
const int32_t TAST_LUFT_AUTO_UM = 3000;  // mit Radantrieb etwas mehr
const int32_t TAST_FEDERWEG_UM = 4000;   // spätestens dann muss die zweite Seite melden (Feder: 6 mm)
const int32_t NULL_FEDERWEG_UM = 2500;   // beim Nullen drücken beide Federn gegeneinander
