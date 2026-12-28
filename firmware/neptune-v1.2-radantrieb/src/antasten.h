// Antasten der Felge mit zwei Endschaltern. Kein Hardwarebezug, läuft auch im Test am PC.
// takt() wird 1000-mal je Sekunde im Interrupt aufgerufen, damit das Zeichnen des
// Bildschirms weder Messwert noch Anhalten verzögert.
#pragma once
#include <stdint.h>
#include "achse.h"
#include "einstellungen.h"

enum { RECHTS_T = 0, LINKS_T = 1 };

// Ein Endschalter. Der Ruhezustand wird gelernt, Öffner und Schließer gehen beide.
class Taster {
 public:
  void lerne(bool roh) { ruhe = roh; kontakt = gesehen = false; n = 0; }
  void takt(bool roh, int32_t pos) {
    if ((roh != ruhe) == kontakt) { n = 0; return; }
    if (n == 0) merk = pos;  // Stellung beim ersten Umschalten, nicht erst nach dem Entprellen
    if (++n < ENTPRELLEN_MS) return;
    n = 0;
    kontakt = !kontakt;
    if (kontakt) { stelle = merk; gesehen = true; }
  }
  volatile bool kontakt = false, gesehen = false;
  volatile int32_t stelle = 0;  // Schritte

 private:
  static const uint8_t ENTPRELLEN_MS = 5;
  bool ruhe = true;
  uint8_t n = 0;
  int32_t merk = 0;
};

class Antasten {
 public:
  enum Ergebnis : uint8_t { GUT, KEIN_KONTAKT, NUR_RECHTS, NUR_LINKS, HAENGT, ABGEBROCHEN, STREIFT };
  explicit Antasten(Achse &a) : achse(a) {}
  Taster t[2];

  void takt(bool rechts, bool links) {
    t[0].takt(rechts, achse.schritte());
    t[1].takt(links, achse.schritte());
    if (phase == ZU) zu();
    else if (phase == AUF && achse.steht()) ende(erg == GUT && (t[0].kontakt || t[1].kontakt) ? HAENGT : erg);
  }

  // Ab hier: Aufruf nur mit gesperrten Interrupts
  bool laeuft() const { return phase != RUHT; }
  Ergebnis ergebnis() const { return erg; }
  void start(bool nullen, int32_t luftUm = TAST_LUFT_UM) {
    nul = nullen;
    luft = luftUm;
    // Nach einem Abbruch kann noch etwas anliegen: erst öffnen, dann neu messen lassen
    if (t[0].kontakt || t[1].kontakt) { abweisen(HAENGT); return; }
    achse.setzeTempo(TAST_TEMPO);
    achse.fahreZuUm(nullen ? achse.istUm() - SEITE_WEG_UM - 3000 : 0);
    phase = ZU;
  }
  void abbrechen() { if (laeuft()) ende(ABGEBROCHEN); }
  // Lage der Felge zur Mitte, plus ist rechts. Enthält den festen Versatz der beiden Taster.
  int32_t mitteUm() const { return (t[0].stelle - t[1].stelle) * 500 / SEITE_SCHRITTE_JE_MM; }

 private:
  enum Phase : uint8_t { RUHT, ZU, AUF };
  void zu() {
    bool r = t[0].kontakt, l = t[1].kontakt;
    if (r && l) {
      int32_t p = t[0].stelle > t[1].stelle ? t[0].stelle : t[1].stelle;
      if (nul) { achse.nullBei(p); achse.setzeTempo(SEITE_TEMPO); oeffnen(SEITE_WEG_UM, GUT); }
      else oeffnen(p * 1000 / SEITE_SCHRITTE_JE_MM + luft, GUT);
    } else if (r || l) {
      // Meldet die zweite Seite nicht, ist meist ein Kabel ab. Vor dem Anschlag der Feder umkehren.
      int32_t weg = (t[r ? 0 : 1].stelle - achse.schritte()) * 1000 / SEITE_SCHRITTE_JE_MM;
      if (weg > (nul ? NULL_FEDERWEG_UM : TAST_FEDERWEG_UM)) abweisen(r ? NUR_RECHTS : NUR_LINKS);
    } else if (achse.steht()) {
      abweisen(KEIN_KONTAKT);
    }
  }
  // Nach einer Störung: beim Nullen ein Stück zurück, beim Messen ganz auf
  void abweisen(Ergebnis e) { oeffnen(nul ? achse.istUm() + 6000 : SEITE_WEG_UM, e); }
  void oeffnen(int32_t um, Ergebnis e) {
    erg = e;
    achse.fahreZuUm(!nul && um > SEITE_WEG_UM ? SEITE_WEG_UM : um);
    phase = AUF;
  }
  void ende(Ergebnis e) { erg = e; phase = RUHT; achse.setzeTempo(SEITE_TEMPO); }

  Achse &achse;
  volatile Phase phase = RUHT;
  volatile Ergebnis erg = GUT;
  bool nul = false;
  int32_t luft = TAST_LUFT_UM;
};

// Die Messwerte einer Radumdrehung
struct Reihe {
  static const uint8_t MAX = 36;
  uint8_t anzahl = 0, stand = 0;
  int16_t um[MAX];
  void beginne(uint8_t n) { anzahl = n; stand = 0; }
  bool voll() const { return stand >= anzahl; }
  void dazu(int32_t x) { if (!voll()) um[stand++] = x; }
  int32_t mittel() const {
    int32_t s = 0;
    for (uint8_t i = 0; i < stand; i++) s += um[i];
    return stand ? (s + (s >= 0 ? stand / 2 : -(stand / 2))) / stand : 0;
  }
  int32_t abweichung(uint8_t i) const { return um[i] - mittel(); }
  uint8_t groesster() const { uint8_t g = 0; for (uint8_t i = 1; i < stand; i++) if (um[i] > um[g]) g = i; return g; }
  uint8_t kleinster() const { uint8_t g = 0; for (uint8_t i = 1; i < stand; i++) if (um[i] < um[g]) g = i; return g; }
  int32_t schlag() const { return stand ? um[groesster()] - um[kleinster()] : 0; }
};
