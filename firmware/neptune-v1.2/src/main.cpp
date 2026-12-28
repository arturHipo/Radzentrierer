// Radzentrierständer auf dem Mainboard des Elegoo Neptune 2 (ZNP Robin Nano V1.2)
#include <stddef.h>
#include "achse.h"
#include "bedienung.h"
#include "board.h"
#include "ui.h"

Achse seite(SEITE_SCHRITTE_JE_MM, SEITE_TEMPO, SEITE_BESCHL);
Achse hoehe(HOEHE_SCHRITTE_JE_MM, HOEHE_TEMPO, HOEHE_BESCHL);
static Bedienung b(seite, hoehe);

struct Einstellungen {
  uint32_t kennung;
  Kalibrierung kal;
  uint8_t seiteUm, hoeheUm, drehen, spiegeln;
  uint32_t summe;
};
static const uint32_t KENNUNG = 0x52414431;
static Einstellungen e;
static bool menue = false;

static uint32_t pruefsumme(const Einstellungen &x) {
  uint32_t h = 2166136261u;
  const uint8_t *p = (const uint8_t *)&x;
  for (size_t i = 0; i < offsetof(Einstellungen, summe); i++) h = (h ^ p[i]) * 16777619u;
  return h;
}
static void speichern() {
  b.halt();
  while (!b.stehen()) {}  // das Schreiben hält den Prozessor kurz an
  e.kennung = KENNUNG;
  e.kal = kal;
  e.summe = pruefsumme(e);
  flashSchreiben(&e, sizeof e);
}

// Mikrometer als mm mit zwei Stellen und Komma
static const char *mm(char *puffer, int32_t um, bool vorzeichen = false) {
  int32_t h = (um + (um >= 0 ? 5 : -5)) / 10;
  char *p = puffer + 12;
  *p = 0;
  bool minus = h < 0;
  if (minus) h = -h;
  for (uint8_t i = 0; i < 3 || h; i++) {
    if (i == 2) *--p = ',';
    *--p = '0' + h % 10;
    h /= 10;
  }
  if (minus) *--p = '-'; else if (vorzeichen) *--p = '+';
  return p;
}
static void verbinde(char *z, const char *a, const char *c) {
  while (*a) *z++ = *a++;
  while (*c) *z++ = *c++;
  *z = 0;
}

static void schrittTasten(uint16_t y, uint16_t h) {
  static const char *const NAME[3] = {"0,02", "0,1", "1 mm"};
  for (uint8_t i = 0; i < 3; i++)
    if (taste(4 + i * 88, y, 84, h, NAME[i], b.stufe() == i ? PETROL : TASTE)) b.waehleStufe(i);
}
static void fahrTasten(uint16_t y, uint16_t h) {
  bool s = b.aktiv() == SEITE;
  if (taste(4, y, 112, h, s ? "Zu" : "Ab", TASTE, true)) b.schritt(-1);
  if (taste(120, y, 112, h, "Auf", TASTE, true)) b.schritt(1);
}

static void schirmNullen() {
  bool s = b.zustand() == Bedienung::NULL_SEITE;
  char p[16];
  text(12, 8, 456, 34, s ? "Nullen 1 von 2: Bolzen" : "Nullen 2 von 2: Messkopf", F_MITTEL, ORANGE, HINTERGRUND);
  text(12, 48, 456, 26, s ? "Das Rad muss heraus sein." : "Messkopf nach unten fahren, bis er 1 bis 2 mm", F_KLEIN, WEISS, HINTERGRUND);
  text(12, 74, 456, 26, s ? "Bolzen schließen, bis sich die Kappen gerade" : "über der Kupplung steht. Nicht aufsetzen.", F_KLEIN, WEISS, HINTERGRUND);
  text(12, 100, 456, 26, s ? "berühren. Zum Schluss mit 0,02 herantasten." : "Hier beginnt der Hub.", F_KLEIN, WEISS, HINTERGRUND);
  schrittTasten(150, 52);
  text(270, 150, 112, 52, mm(p, b.ist(b.aktiv()), true), F_MITTEL, GRAU, HINTERGRUND, MITTE);
  if (taste(386, 150, 90, 52, "Menü")) { menue = true; return; }
  fahrTasten(212, 104);
  if (taste(240, 212, 236, 104, "Das ist Null", PETROL)) b.istNull();
}

static void anzeige(uint8_t n, uint16_t x) {
  bool aktiv = b.aktiv() == n;
  char p[16], q[24];
  text(x, 4, 234, 30, n == SEITE ? "  Seite, je Bolzen" : "  Höhe", F_KLEIN, aktiv ? SCHWARZ : GRAU, aktiv ? ORANGE : FELD);
  text(x, 34, 234, 76, mm(p, b.ist(n)), F_GROSS, aktiv ? WEISS : GRAU, FELD, MITTE);
  if (b.hatMarke(n)) verbinde(q, "Marke ", mm(p, b.zurMarke(n), true));
  else verbinde(q, "keine Marke", "");
  text(x, 110, 234, 36, q, b.hatMarke(n) ? F_MITTEL : F_KLEIN, b.hatMarke(n) ? ORANGE : GRAU, FELD, MITTE);
}

static void schirmMessen() {
  char p[16], q[24];
  anzeige(SEITE, 4);
  anzeige(HOEHE, 242);
  if (angetipptIn(4, 4, 234, 142)) b.waehleAchse(SEITE);
  if (angetipptIn(242, 4, 234, 142)) b.waehleAchse(HOEHE);
  schrittTasten(152, 54);
  verbinde(q, mm(p, b.ist(SEITE) * 2), " mm");
  text(270, 152, 112, 26, "Bolzen offen", F_KLEIN, GRAU, HINTERGRUND, MITTE);
  text(270, 178, 112, 28, q, F_KLEIN, WEISS, HINTERGRUND, MITTE);
  if (taste(386, 152, 90, 54, "Menü")) { menue = true; return; }
  if (b.faehrt()) {
    text(4, 212, 472, 104, "Fährt. Zum Anhalten antippen.", F_MITTEL, WEISS, ROT, MITTE);
    return;
  }
  fahrTasten(212, 104);
  if (taste(240, 212, 112, 104, "Marke", PETROL)) b.setzeMarke();
  uint8_t n = b.aktiv();
  bool zurueck = b.geparkt(n) && b.hatMarke(n);
  if (taste(356, 212, 120, 104, zurueck ? "Heran" : n == SEITE ? "Öffnen" : "Senken", TASTE, false,
            zurueck ? "1 mm vor Marke" : "ganz"))
    b.parkenOderAnfahren();
}

static void schirmMenue() {
  char p[8];
  static const char HEX[] = "0123456789ABCDEF";
  for (uint8_t i = 0; i < 4; i++) p[i] = HEX[lcdKennung >> (12 - 4 * i) & 15];
  p[4] = 0;
  char q[24];
  verbinde(q, "Display ", p);
  text(12, 4, 300, 34, "Menü", F_MITTEL, ORANGE, HINTERGRUND);
  text(320, 4, 148, 34, q, F_KLEIN, GRAU, HINTERGRUND, RECHTS);
  if (taste(4, 42, 234, 66, "Neu nullen")) { b.neuNullen(); menue = false; return; }
  if (taste(242, 42, 234, 66, "Touch einstellen")) { b.halt(); kalibrieren(); speichern(); neuerSchirm(); return; }
  bool s = taste(4, 112, 234, 66, "Motor Seite", TASTE, false, e.seiteUm ? "umgekehrt" : "normal");
  bool h = taste(242, 112, 234, 66, "Motor Höhe", TASTE, false, e.hoeheUm ? "umgekehrt" : "normal");
  if (s || h) {
    e.seiteUm ^= s;
    e.hoeheUm ^= h;
    speichern();
    umkehren(e.seiteUm, e.hoeheUm);
    b.neuNullen();  // mit anderer Laufrichtung stimmt die alte Null nicht mehr
  }
  bool d = taste(4, 182, 234, 66, "Bild drehen"), k = taste(242, 182, 234, 66, "Bild spiegeln");
  if (d || k) {
    e.drehen ^= d;
    e.spiegeln ^= k;
    b.halt();
    lcdStart(e.drehen, e.spiegeln);
    kalibrieren();
    speichern();
    neuerSchirm();
    return;
  }
  if (taste(4, 252, 472, 64, "Zurück", PETROL)) menue = false;
}

int main() {
  boardStart();
  const Einstellungen *alt = (const Einstellungen *)flashLesen();
  bool gueltig = alt->kennung == KENNUNG && alt->summe == pruefsumme(*alt);
  if (gueltig) { e = *alt; kal = e.kal; }
  umkehren(e.seiteUm, e.hoeheUm);
  lcdStart(e.drehen, e.spiegeln);
  if (!gueltig) { kalibrieren(); speichern(); }
  motorenEin();  // ab jetzt halten beide Motoren ihre Stellung

  uint8_t gezeigt = 255;
  for (;;) {
    uiTakt();
    b.pflegen();
    if (b.faehrt() && angetippt()) { b.halt(); beruehrungVerbrauchen(); }
    // Bei jedem Wechsel der Ansicht alles neu zeichnen
    uint8_t soll = menue ? 10 : b.zustand() == Bedienung::MESSEN ? (b.faehrt() ? 3 : 2) : b.zustand();
    if (soll != gezeigt) {
      if (gezeigt != 255) beruehrungVerbrauchen();
      gezeigt = soll;
      neuerSchirm();
    }
    if (menue) schirmMenue();
    else if (b.zustand() == Bedienung::MESSEN) schirmMessen();
    else schirmNullen();
  }
}
