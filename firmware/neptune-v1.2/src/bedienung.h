// Ablauf beim Nullen und Messen. Kein Hardwarebezug, läuft auch im Test am PC.
#pragma once
#include <stdint.h>
#include "achse.h"
#include "einstellungen.h"

enum { SEITE = 0, HOEHE = 1 };

// Sperrt Interrupts, solange die Achsen verändert oder gelesen werden
struct Sperre { Sperre(); ~Sperre(); uint32_t alt; };

class Bedienung {
 public:
  enum Zustand : uint8_t { NULL_SEITE, NULL_HOEHE, MESSEN };
  static const int32_t SCHRITT_UM[3];

  Bedienung(Achse &seite, Achse &hoehe) : achsen{&seite, &hoehe} {}

  Zustand zustand() const { return zust; }
  uint8_t aktiv() const { return akt; }
  uint8_t stufe() const { return stu; }
  bool faehrt() const { return langeFahrt; }
  bool hatMarke(uint8_t n) const { return markeDa[n]; }
  int32_t zurMarke(uint8_t n) const { return ist(n) - marke[n]; }
  int32_t ist(uint8_t n) const { Sperre s; return achsen[n]->istUm(); }
  bool geparkt(uint8_t n) const { return soll[n] == park(n); }
  bool stehen() const { Sperre s; return achsen[0]->steht() && achsen[1]->steht(); }

  void neuNullen() {
    halt();
    zust = NULL_SEITE; akt = SEITE; stu = 1;
    markeDa[0] = markeDa[1] = false;
  }
  void waehleAchse(uint8_t n) { if (zust == MESSEN) akt = n; }
  void waehleStufe(uint8_t s) { stu = s; }

  // Einen Schritt fahren: +1 öffnet oder hebt, -1 schließt oder senkt.
  // Läuft das Ziel zu weit voraus, wird der Wunsch verworfen. So läuft beim
  // Loslassen der Taste höchstens zwei Schritte weit nach.
  void schritt(int8_t richtung) {
    int32_t offen = soll[akt] - ist(akt);
    if (offen < 0) offen = -offen;
    if (offen > SCHRITT_UM[stu]) return;
    int32_t neu = soll[akt] + richtung * SCHRITT_UM[stu];
    fahre(akt, zust == MESSEN ? begrenze(neu, WEG_UM[akt]) : neu);
  }

  // Bestätigt beim Nullen die aktuelle Stellung
  void istNull() {
    if (zust == NULL_SEITE) {
      setzeNull(SEITE);
      fahre(SEITE, WEG_UM[SEITE]);  // Bolzen öffnen, damit das Rad Platz hat
      zust = NULL_HOEHE; akt = HOEHE; stu = 2;
    } else if (zust == NULL_HOEHE) {
      setzeNull(HOEHE);
      zust = MESSEN; akt = SEITE; stu = 1;
    }
  }

  void setzeMarke() {
    if (zust != MESSEN) return;
    marke[akt] = ist(akt);
    markeDa[akt] = true;
  }

  // Zur Parkstellung fahren, von dort wieder kurz vor die Marke
  void parkenOderAnfahren() {
    if (zust != MESSEN) return;
    if (!geparkt(akt)) fahre(akt, park(akt));
    else if (markeDa[akt]) fahre(akt, begrenze(marke[akt] + (akt == SEITE ? VORHALT_UM : -VORHALT_UM), WEG_UM[akt]));
    else return;
    langeFahrt = true;
  }

  void halt() {
    for (uint8_t n = 0; n < 2; n++) {
      Sperre s;
      achsen[n]->anhalten();
      soll[n] = achsen[n]->zielUm();
    }
    langeFahrt = false;
  }

  void pflegen() { if (langeFahrt && stehen()) langeFahrt = false; }

 private:
  static const int32_t WEG_UM[2];
  static int32_t park(uint8_t n) { return n == SEITE ? WEG_UM[SEITE] : 0; }
  static int32_t begrenze(int32_t x, int32_t max) { return x < 0 ? 0 : x > max ? max : x; }
  void fahre(uint8_t n, int32_t um) { Sperre s; soll[n] = um; achsen[n]->fahreZuUm(um); }
  void setzeNull(uint8_t n) { Sperre s; achsen[n]->hierIstNull(); soll[n] = 0; }

  Achse *const achsen[2];
  int32_t soll[2] = {0, 0}, marke[2] = {0, 0};
  bool markeDa[2] = {false, false}, langeFahrt = false;
  Zustand zust = NULL_SEITE;
  uint8_t akt = SEITE, stu = 1;
};
