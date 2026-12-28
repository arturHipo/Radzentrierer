// Eine Schrittmotorachse mit Rampe. Kein Arduino-Bezug, läuft auch im Test am PC.
// tick() wird 10000-mal je Sekunde aufgerufen, regeln() 1000-mal je Sekunde.
#pragma once
#include <stdint.h>

const uint16_t TAKT_HZ = 10000;

class Achse {
 public:
  Achse(int32_t schritteJeMm, uint16_t tempo, uint16_t beschl)
      : jeMm(schritteJeMm), vMax(tempo), a(beschl) {}

  // Liefert +1 oder -1, wenn jetzt ein Schritt fällig ist, sonst 0.
  int8_t tick() {
    if (v == 0) return 0;
    phase += v;
    if (phase < TAKT_HZ) return 0;
    phase -= TAKT_HZ;
    pos += richtung;
    if (pos == ziel && v <= 2 * V_MIN) v = 0;
    return richtung;
  }

  void regeln() {
    int32_t rest = ziel - pos;
    if (v == 0) {
      if (rest == 0) return;
      richtung = rest > 0 ? 1 : -1;
      phase = 0;
      v = V_MIN;
      return;
    }
    int32_t voraus = richtung > 0 ? rest : -rest;
    const uint16_t dv = a / 1000;
    if (voraus <= 0) {  // Ziel liegt hinter uns: bremsen, dann umkehren
      if (v > V_MIN + dv) v -= dv; else v = 0;
      return;
    }
    if (voraus > 40000) voraus = 40000;
    voraus -= v >> 8;  // Reserve für die eine Millisekunde bis zum nächsten Regeln
    if (voraus < 0) voraus = 0;
    if ((uint32_t)v * v >= (uint32_t)voraus * 2 * a) {
      v = v > V_MIN + dv ? v - dv : V_MIN;
    } else {
      v = v + dv < vMax ? v + dv : v > vMax + dv ? v - dv : vMax;
    }
  }

  // Ab hier: Aufruf nur mit gesperrten Interrupts (siehe Sperre im Sketch)
  void fahreZu(int32_t schritt) { ziel = schritt; }
  void fahreZuUm(int32_t um) { ziel = inSchritte(um); }
  void anhalten() {
    int32_t rest = (ziel - pos) * richtung;
    int32_t bremsweg = v == 0 ? 0 : (int32_t)((uint32_t)v * v / (2UL * a) + 1);
    if (rest > bremsweg || rest < 0) ziel = pos + richtung * bremsweg;
  }
  void hierIstNull() { pos = 0; ziel = 0; v = 0; }
  void nullBei(int32_t schritt) { pos -= schritt; ziel -= schritt; }
  void setzeTempo(uint16_t tempo) { vMax = tempo; }
  int32_t zielUm() const { return ziel * 1000 / jeMm; }
  int32_t istUm() const { return pos * 1000 / jeMm; }
  bool steht() const { return v == 0 && pos == ziel; }
  int32_t schritte() const { return pos; }

 private:
  static const uint16_t V_MIN = 100;
  int32_t inSchritte(int32_t um) const {
    int32_t x = um * jeMm;
    return (x + (x >= 0 ? 500 : -500)) / 1000;
  }
  const int32_t jeMm;
  volatile uint16_t vMax;
  const uint16_t a;
  volatile int32_t pos = 0, ziel = 0;
  volatile uint16_t v = 0;
  uint16_t phase = 0;
  volatile int8_t richtung = 1;
};
