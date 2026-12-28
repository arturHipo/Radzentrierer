// Ablauf beim Nullen und Messen. Kein Hardwarebezug, läuft auch im Test am PC.
#pragma once
#include <stdint.h>
#include "achse.h"
#include "antasten.h"
#include "einstellungen.h"

enum { SEITE = 0, HOEHE = 1 };

// Sperrt Interrupts, solange die Achsen verändert oder gelesen werden
struct Sperre { Sperre(); ~Sperre(); uint32_t alt; };

class Bedienung {
 public:
  enum Zustand : uint8_t { TASTER, NULL_SEITE, NULL_HOEHE, MESSEN, WAHL, REIHE, ERGEBNIS, LERNEN };
  static const int32_t SCHRITT_UM[3];

  Bedienung(Achse &seite, Achse &hoehe, Antasten &tasten, Achse &radachse) : achsen{&seite, &hoehe}, tast(tasten), rad(radachse) {}

  Zustand zustand() const { return zust; }
  uint8_t aktiv() const { return akt; }
  uint8_t stufe() const { return stu; }
  bool faehrt() const { return langeFahrt; }
  bool hatMarke(uint8_t n) const { return markeDa[n]; }
  int32_t zurMarke(uint8_t n) const { return ist(n) - marke[n]; }
  int32_t ist(uint8_t n) const { Sperre s; return achsen[n]->istUm(); }
  bool geparkt(uint8_t n) const { return soll[n] == park(n); }
  bool stehen() const { Sperre s; return achsen[0]->steht() && achsen[1]->steht() && rad.steht(); }

  void neuNullen() {
    halt();
    zust = mitTaster ? NULL_SEITE : TASTER; akt = SEITE; stu = 1;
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

  // ---------- Antasten mit den Endschaltern ----------
  bool gesehen(uint8_t n) const { return tast.t[n].gesehen; }
  bool gedrueckt(uint8_t n) const { return tast.t[n].kontakt; }
  bool tasterDa() const { return mitTaster; }
  void ohneTaster() { if (zust == TASTER) zust = NULL_SEITE; }
  void nullAntasten() { if (zust == NULL_SEITE && mitTaster) starte(true); }
  void zurWahl() { if (zust == MESSEN && mitTaster) zust = WAHL; }
  void beginneReihe(uint8_t punkte) {
    if (zust != WAHL && zust != ERGEBNIS) return;
    r.beginne(punkte);
    gewendet = false;
    mld = Antasten::GUT;
    zust = REIHE;
  }
  // Zweite Umdrehung mit gewendetem Rad. Sie trennt den Versatz der Taster von der Lage der Felge.
  void beginneGewendet() {
    if (zust != ERGEBNIS || gewendet) return;
    ersteMitte = r.mittel();
    r.beginne(r.anzahl);
    gewendet = true;
    mld = Antasten::GUT;
    zust = REIHE;
  }
  void messePunkt() { if (zust == REIHE && !r.voll()) starte(false); }
  void punktZurueck() { if (zust == REIHE && r.stand && !langeFahrt) r.stand--; }
  void zuMessen() {
    if (zust == MESSEN) return;
    halt();
    zust = MESSEN; akt = SEITE;
    fahre(SEITE, WEG_UM[SEITE]);
    langeFahrt = true;
  }
  const Reihe &reihe() const { return r; }
  bool istGewendet() const { return gewendet; }
  Antasten::Ergebnis meldung() const { return mld; }
  // Lage der Felge neben der Mitte des Ständers, plus ist rechts. Gilt für die erste Umdrehung.
  int32_t aussermitte() const { return gewendet ? (ersteMitte - r.mittel()) / 2 : r.mittel() - versatzUm; }
  // ---------- Radantrieb ----------
  int32_t umfang = 0;  // Motorschritte je Radumdrehung, 0 = noch nicht eingelernt
  // Der Motor hält das Rad nur, solange er gebraucht wird. Sonst dreht es sich von Hand.
  bool radHaelt() const { return autom != AUS || (zust == LERNEN && lern != 0); }
  bool automatisch() const { return autom != AUS; }
  uint8_t lernSchritt() const { return lern; }
  void zumLernen() {
    if (zust != REIHE || langeFahrt) return;
    zust = LERNEN; lern = 0; mld = Antasten::GUT;
    fahre(SEITE, WEG_UM[SEITE]);
  }
  void lernStart() {
    if (zust != LERNEN || lern != 0 || !stehen() || beruehrt()) return;
    Sperre s;
    rad.hierIstNull();
    rad.fahreZu(RAD_MAX);
    lern = 1;
  }
  // Marke wieder da: bremsen und auf die angetippte Stelle zurück
  void lernDa() {
    if (zust != LERNEN || lern != 1) return;
    Sperre s;
    rad.fahreZu(rad.schritte());
    lern = 2;
  }
  void lernFein(int8_t richtung) { if (zust == LERNEN && lern == 2 && stehen()) { Sperre s; rad.fahreZu(rad.schritte() + richtung * 2 * RAD_JE_MM); } }
  bool lernFertig() {
    if (zust != LERNEN || lern != 2 || !stehen()) return false;
    Sperre s;
    int32_t u = rad.schritte();
    lern = 0;
    if (u < RAD_MIN || u > RAD_MAX) return false;
    umfang = u;
    zust = REIHE;
    return true;
  }
  void lernEnde() { if (zust == LERNEN) { halt(); lern = 0; zust = REIHE; } }
  // Eine ganze Umdrehung selbst messen, beginnend am jetzigen Punkt
  void messeRundum() {
    if (zust != REIHE || !umfang || langeFahrt || !stehen()) return;
    r.beginne(r.anzahl);
    { Sperre s; rad.hierIstNull(); }
    autom = TASTET;
    starte(false);
  }

  bool versatzBekannt = false;
  int16_t versatzUm = 0;

  void halt() {
    { Sperre s; tast.abbrechen(); rad.anhalten(); }
    autom = AUS;
    for (uint8_t n = 0; n < 2; n++) {
      Sperre s;
      achsen[n]->anhalten();
      soll[n] = achsen[n]->zielUm();
    }
    langeFahrt = false;
  }

  void pflegen(uint32_t jetzt) {
    dreheWeiter(jetzt);
    if (zust == TASTER && gesehen(0) && gesehen(1) && !gedrueckt(0) && !gedrueckt(1)) {
      mitTaster = true;
      zust = NULL_SEITE;
    }
    if (tastet) {
      { Sperre s; if (tast.laeuft()) return; soll[SEITE] = achsen[SEITE]->zielUm(); }
      tastet = false;
      mld = tast.ergebnis();
      if (mld == Antasten::GUT) {
        if (zust == NULL_SEITE) { zust = NULL_HOEHE; akt = HOEHE; stu = 2; }
        else if (zust == REIHE) punktFertig();
        if (autom == TASTET) dreheZum(r.stand);
      } else autom = AUS;
    }
    if (langeFahrt && autom == AUS && stehen()) langeFahrt = false;
  }

 private:
  static const int32_t WEG_UM[2];
  static int32_t park(uint8_t n) { return n == SEITE ? WEG_UM[SEITE] : 0; }
  static int32_t begrenze(int32_t x, int32_t max) { return x < 0 ? 0 : x > max ? max : x; }
  void fahre(uint8_t n, int32_t um) { Sperre s; soll[n] = um; achsen[n]->fahreZuUm(um); }
  void setzeNull(uint8_t n) { Sperre s; achsen[n]->hierIstNull(); soll[n] = 0; }

  bool beruehrt() const { return tast.t[0].kontakt || tast.t[1].kontakt; }
  void dreheZum(uint8_t punkt) {
    Sperre s;
    rad.fahreZu(umfang * punkt / r.anzahl);
    autom = DREHT;
  }
  void dreheWeiter(uint32_t jetzt) {
    if (zust == LERNEN && lern == 1 && stehen()) lern = 2;  // Marke verpasst, das Rad steht
    bool dreht = autom == DREHT || (zust == LERNEN && lern == 1);
    if (dreht && beruehrt()) {  // Felge streift einen Bolzen: nicht weiterziehen
      halt();
      lern = 0;
      mld = Antasten::STREIFT;
      { Sperre s; soll[SEITE] = WEG_UM[SEITE]; achsen[SEITE]->fahreZuUm(WEG_UM[SEITE]); }
      langeFahrt = true;
      return;
    }
    if (autom == DREHT) {
      if (!stehen()) return;
      if (r.voll()) { autom = AUS; return; }  // wieder am Ausgangspunkt
      autom = RUHT;
      seit = jetzt;
    } else if (autom == RUHT && jetzt - seit >= RAD_RUHE_MS) {
      autom = TASTET;
      langeFahrt = false;
      starte(false);
    }
  }
  void starte(bool nullen) {
    if (langeFahrt || !stehen()) return;
    Sperre s;
    tast.start(nullen, autom == AUS ? TAST_LUFT_UM : TAST_LUFT_AUTO_UM);
    tastet = langeFahrt = true;
  }
  void punktFertig() {
    r.dazu(tast.mitteUm());
    if (!r.voll()) return;
    if (gewendet) { versatzUm = (ersteMitte + r.mittel()) / 2; versatzBekannt = true; }
    zust = ERGEBNIS;
  }

  Achse *const achsen[2];
  Antasten &tast;
  Achse &rad;
  enum Automatik : uint8_t { AUS, TASTET, DREHT, RUHT };
  Automatik autom = AUS;
  uint8_t lern = 0;
  uint32_t seit = 0;
  Reihe r;
  int32_t ersteMitte = 0;
  bool mitTaster = false, tastet = false, gewendet = false;
  Antasten::Ergebnis mld = Antasten::GUT;
  int32_t soll[2] = {0, 0}, marke[2] = {0, 0};
  bool markeDa[2] = {false, false}, langeFahrt = false;
  Zustand zust = TASTER;
  uint8_t akt = SEITE, stu = 1;
};
