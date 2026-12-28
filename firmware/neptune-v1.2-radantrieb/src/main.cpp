// Radzentrierständer auf dem Mainboard des Elegoo Neptune 2 (ZNP Robin Nano V1.2)
#include <stddef.h>
#include "achse.h"
#include "bedienung.h"
#include "board.h"
#include "ui.h"

Achse seite(SEITE_SCHRITTE_JE_MM, SEITE_TEMPO, SEITE_BESCHL);
Achse hoehe(HOEHE_SCHRITTE_JE_MM, HOEHE_TEMPO, HOEHE_BESCHL);
Achse rad(RAD_JE_MM, RAD_TEMPO, RAD_BESCHL);
Antasten tasten(seite);
static Bedienung b(seite, hoehe, tasten, rad);

struct Einstellungen {
  uint32_t kennung;
  Kalibrierung kal;
  uint8_t seiteUm, hoeheUm, drehen, spiegeln;
  int16_t versatzUm, versatzDa;
  int32_t umfang;
  uint32_t summe;
};
static const uint32_t KENNUNG = 0x52414433;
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
  e.versatzUm = b.versatzUm;
  e.versatzDa = b.versatzBekannt;
  e.umfang = b.umfang;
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

static const char *meldungText() {
  switch (b.meldung()) {
    case Antasten::KEIN_KONTAKT: return "Kein Schalter hat gemeldet. Kabel und Rad prüfen.";
    case Antasten::NUR_RECHTS: return "Links kam keine Meldung. Kabel und Feder prüfen.";
    case Antasten::NUR_LINKS: return "Rechts kam keine Meldung. Kabel und Feder prüfen.";
    case Antasten::HAENGT: return "Ein Schalter war noch gedrückt. Bitte wiederholen.";
    case Antasten::ABGEBROCHEN: return "Angehalten.";
    case Antasten::STREIFT: return "Die Felge streift einen Bolzen. Öfter messen.";
    default: return "";
  }
}
static bool laufend(uint16_t y, uint16_t h) {
  if (b.faehrt()) text(4, y, 472, h, "Fährt. Zum Anhalten antippen.", F_MITTEL, WEISS, ROT, MITTE);
  return b.faehrt();
}

static void schirmTaster() {
  text(12, 8, 456, 34, "Endschalter prüfen", F_MITTEL, ORANGE, HINTERGRUND);
  text(12, 48, 456, 26, "Drücke erst die rechte, dann die linke Kuppe", F_KLEIN, WEISS, HINTERGRUND);
  text(12, 74, 456, 26, "mit dem Finger nach außen und lass wieder los.", F_KLEIN, WEISS, HINTERGRUND);
  text(12, 100, 456, 26, "Vertauscht? Dann die Stecker X und Y tauschen.", F_KLEIN, GRAU, HINTERGRUND);
  for (uint8_t n = 0; n < 2; n++) {
    const char *t = b.gedrueckt(n) ? "gedrückt" : b.gesehen(n) ? "in Ordnung" : "wartet";
    uint16_t x = n == RECHTS_T ? 242 : 4;
    text(x, 140, 234, 30, n == RECHTS_T ? "  Rechts" : "  Links", F_KLEIN, GRAU, FELD);
    text(x, 170, 234, 50, t, F_MITTEL, b.gesehen(n) ? WEISS : GRAU, b.gedrueckt(n) ? ORANGE : b.gesehen(n) ? PETROL : FELD, MITTE);
  }
  if (taste(4, 240, 350, 76, "Ohne Endschalter weiter")) { b.ohneTaster(); return; }
  if (taste(358, 240, 118, 76, "Menü")) menue = true;
}

static void schirmNullen() {
  bool s = b.zustand() == Bedienung::NULL_SEITE;
  char p[16];
  text(12, 8, 456, 34, s ? "Nullen 1 von 2: Bolzen" : "Nullen 2 von 2: Messkopf", F_MITTEL, ORANGE, HINTERGRUND);
  text(12, 48, 456, 26, s ? "Das Rad muss heraus sein." : "Messkopf nach unten fahren, bis er 1 bis 2 mm", F_KLEIN, WEISS, HINTERGRUND);
  bool automatik = s && b.tasterDa();
  if (automatik) {
    text(12, 74, 456, 26, "Prüfe zuerst: Zu muss die Bolzen schließen.", F_KLEIN, WEISS, HINTERGRUND);
    text(12, 100, 456, 26, meldungText(), F_KLEIN, ORANGE, HINTERGRUND);
    if (laufend(150, 166)) return;
    b.waehleStufe(2);
    if (taste(4, 150, 96, 80, "Zu", TASTE, false, "1 mm")) b.schritt(-1);
    if (taste(4, 236, 96, 80, "Auf", TASTE, false, "1 mm")) b.schritt(1);
    if (taste(104, 150, 250, 166, "Nullen", PETROL, false, "Finger weg von den Bolzen")) b.nullAntasten();
    if (taste(358, 150, 118, 166, "Menü")) menue = true;
    return;
  }
  text(12, 74, 456, 26, s ? "Bolzen schließen, bis sich die Kuppen gerade" : "über der Kupplung steht. Nicht aufsetzen.", F_KLEIN, WEISS, HINTERGRUND);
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
  if (b.tasterDa()) {
    if (taste(270, 152, 112, 54, "Schlag", PETROL) && !b.faehrt()) { b.zurWahl(); return; }
  } else {
    verbinde(q, mm(p, b.ist(SEITE) * 2), " mm");
    text(270, 152, 112, 26, "Bolzen offen", F_KLEIN, GRAU, HINTERGRUND, MITTE);
    text(270, 178, 112, 28, q, F_KLEIN, WEISS, HINTERGRUND, MITTE);
  }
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

static const char *zahl(char *puffer, uint8_t n) {
  char *p = puffer + 4;
  *p = 0;
  do { *--p = '0' + n % 10; n /= 10; } while (n);
  return p;
}
// "0,45 rechts" oder "0,45 links"
static void lage(char *z, int32_t um) {
  char p[16];
  verbinde(z, mm(p, um < 0 ? -um : um), um > 4 ? " rechts" : um < -4 ? " links" : "");
}

static void schirmWahl() {
  static const uint8_t PUNKTE[8] = {5, 8, 10, 16, 20, 24, 28, 32};
  char p[8];
  text(12, 8, 456, 34, "Seitenschlag messen", F_MITTEL, ORANGE, HINTERGRUND);
  text(12, 46, 456, 26, "Wie viele Punkte je Umdrehung? Am genauesten", F_KLEIN, WEISS, HINTERGRUND);
  text(12, 72, 456, 26, "ist einer je Speiche. Beginne am Ventil.", F_KLEIN, WEISS, HINTERGRUND);
  for (uint8_t i = 0; i < 8; i++)
    if (taste(4 + (i % 4) * 119, 106 + (i / 4) * 72, 115, 68, zahl(p, PUNKTE[i]), PETROL)) { b.beginneReihe(PUNKTE[i]); return; }
  if (taste(4, 254, 115, 62, "36", PETROL)) { b.beginneReihe(36); return; }
  if (taste(123, 254, 234, 62, "Anderes Rad", TASTE, false, b.umfang ? "Umfang neu lernen" : "noch nicht gelernt")) b.umfang = 0;
  if (taste(361, 254, 115, 62, "Zurück")) b.zuMessen();
}

// Balken nach oben: Felge steht rechts, nach unten: links. Bezug ist der Mittelwert.
static void balken(uint16_t y, uint16_t h, bool neu) {
  static uint8_t gezeichnet = 255;
  const Reihe &r = b.reihe();
  if (!neu && gezeichnet == r.stand) return;
  gezeichnet = r.stand;
  int32_t max = 250;
  for (uint8_t i = 0; i < r.stand; i++) { int32_t a = r.abweichung(i); if (a < 0) a = -a; while (a > max) max *= 2; }
  const uint16_t mitte = y + h / 2, halb = h / 2 - 2, breit = 456 / r.anzahl;
  flaeche(4, y, 472, h, FELD);
  for (uint8_t i = 0; i < r.stand; i++) {
    int32_t a = r.abweichung(i);
    uint16_t l = (a < 0 ? -a : a) * halb / max;
    bool spitze = r.voll() && (i == r.groesster() || i == r.kleinster());
    if (l) flaeche(12 + i * breit, a > 0 ? mitte - l : mitte + 1, breit > 4 ? breit - 2 : breit, l, spitze ? ORANGE : PETROL);
  }
  flaeche(4, mitte, 472, 1, GRAU);
}

static void schirmReihe(bool neu) {
  const Reihe &r = b.reihe();
  char p[8], q[8], t[24], u[32];
  verbinde(t, "Punkt ", zahl(p, r.voll() ? r.anzahl : r.stand + 1));
  verbinde(u, t, " von ");
  verbinde(t, u, zahl(q, r.anzahl));
  text(12, 4, 230, 34, t, F_MITTEL, ORANGE, HINTERGRUND);
  text(244, 4, 224, 34, b.istGewendet() ? "Rad gewendet" : "", F_KLEIN, GRAU, HINTERGRUND, RECHTS);
  bool still = b.meldung() == Antasten::GUT;
  text(12, 40, 456, 26, still ? b.automatisch() ? "Der Motor dreht. Hände weg vom Rad." : "Rad zum nächsten Punkt drehen und loslassen." : meldungText(), F_KLEIN, still ? WEISS : ORANGE, HINTERGRUND);
  balken(72, 130, neu);
  if (laufend(212, 104)) return;
  if (taste(4, 212, 116, 104, "Messen", PETROL, false, "ein Punkt")) b.messePunkt();
  if (taste(124, 212, 114, 104, "Motor", PETROL, false, "rundum")) { if (b.umfang) b.messeRundum(); else b.zumLernen(); return; }
  if (taste(242, 212, 126, 104, "Zurück", TASTE, false, "einen Punkt")) b.punktZurueck();
  if (taste(372, 212, 104, 104, "Ende")) b.zuMessen();
}

static void schirmLernen() {
  uint8_t n = b.lernSchritt();
  text(12, 8, 456, 34, "Radumfang einlernen", F_MITTEL, ORANGE, HINTERGRUND);
  text(12, 48, 456, 26, n == 0 ? "Rolle an die Felge klappen. Eine Marke auf die" : n == 1 ? "Das Rad macht eine Umdrehung. Tippe, sobald" : "Stelle die Marke mit - und + genau auf die", F_KLEIN, WEISS, HINTERGRUND);
  text(12, 74, 456, 26, n == 0 ? "Felge kleben und ihre Stelle merken." : n == 1 ? "die Marke wieder an ihrer Stelle ist." : "alte Stelle, dann Passt.", F_KLEIN, WEISS, HINTERGRUND);
  text(12, 100, 456, 26, n == 0 ? b.meldung() == Antasten::STREIFT ? meldungText() : "Hände weg von Rad und Rolle." : "", F_KLEIN, ORANGE, HINTERGRUND);
  if (n == 0) {
    if (taste(4, 150, 350, 166, "Rad drehen", PETROL)) b.lernStart();
    if (taste(358, 150, 118, 166, "Zurück")) b.lernEnde();
  } else if (n == 1) {
    if (taste(4, 150, 350, 166, "Marke ist da", PETROL)) b.lernDa();
    if (taste(358, 150, 118, 166, "Halt", ROT)) b.lernEnde();
  } else {
    if (taste(4, 150, 114, 166, "-", TASTE, false, "zurück")) b.lernFein(-1);
    if (taste(122, 150, 114, 166, "+", TASTE, false, "vor")) b.lernFein(1);
    if (taste(240, 150, 114, 166, "Passt", PETROL)) b.lernFertig();
    if (taste(358, 150, 118, 166, "Abbruch")) b.lernEnde();
  }
}

static void schirmErgebnis(bool neu) {
  const Reihe &r = b.reihe();
  char p[16], q[24], t[64];
  uint8_t g = r.groesster(), k = r.kleinster();
  verbinde(t, "Seitenschlag ", mm(p, r.schlag()));
  verbinde(q, t, " mm");
  text(12, 4, 456, 34, q, F_MITTEL, ORANGE, HINTERGRUND);
  char z[8];
  lage(q, r.abweichung(g)); verbinde(t, "Punkt ", zahl(z, g + 1));
  text(12, 40, 100, 26, t, F_KLEIN, WEISS, HINTERGRUND); text(112, 40, 126, 26, q, F_KLEIN, WEISS, HINTERGRUND);
  lage(q, r.abweichung(k)); verbinde(t, "Punkt ", zahl(z, k + 1));
  text(242, 40, 100, 26, t, F_KLEIN, WEISS, HINTERGRUND); text(342, 40, 126, 26, q, F_KLEIN, WEISS, HINTERGRUND);
  balken(72, 108, neu);
  if (b.istGewendet() || b.versatzBekannt) {
    lage(q, b.aussermitte());
    verbinde(t, "Neben der Mitte: ", q);
  } else verbinde(t, "Mitte noch unbekannt, dazu das Rad wenden.", "");
  text(12, 184, 456, 26, t, F_KLEIN, WEISS, HINTERGRUND);
  if (b.istGewendet()) text(12, 210, 456, 24, "Seite gilt für die Lage vor dem Wenden.", F_KLEIN, GRAU, HINTERGRUND);
  if (laufend(238, 78)) return;
  if (taste(4, 238, 154, 78, "Nochmal", PETROL)) { b.beginneReihe(r.anzahl); return; }
  if (!b.istGewendet() && taste(162, 238, 154, 78, "Wenden", TASTE, false, "Mitte prüfen")) { b.beginneGewendet(); return; }
  if (taste(320, 238, 156, 78, "Fertig")) b.zuMessen();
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
  if (!gueltig) kalibrieren();
  b.versatzUm = e.versatzUm;
  b.versatzBekannt = e.versatzDa;
  b.umfang = e.umfang;
  if (!gueltig) speichern();
  tasterLernen();
  motorenEin();  // ab jetzt halten beide Motoren ihre Stellung

  uint8_t gezeigt = 255;
  for (;;) {
    uiTakt();
    b.pflegen(ms());
    radMotor(b.radHaelt());
    if (b.faehrt() && angetippt()) { b.halt(); beruehrungVerbrauchen(); }
    // Bei jedem Wechsel der Ansicht alles neu zeichnen
    uint8_t soll = menue ? 40 : b.zustand() == Bedienung::LERNEN ? 30 + b.lernSchritt() : b.zustand() * 2 + b.faehrt();
    bool wechsel = soll != gezeigt;
    if (wechsel) {
      if (gezeigt != 255) beruehrungVerbrauchen();
      gezeigt = soll;
      neuerSchirm();
    }
    if (menue) schirmMenue();
    else if (b.zustand() == Bedienung::MESSEN) schirmMessen();
    else if (b.zustand() == Bedienung::TASTER) schirmTaster();
    else if (b.zustand() == Bedienung::WAHL) schirmWahl();
    else if (b.zustand() == Bedienung::REIHE) schirmReihe(wechsel);
    else if (b.zustand() == Bedienung::LERNEN) schirmLernen();
    else if (b.zustand() == Bedienung::ERGEBNIS) schirmErgebnis(wechsel);
    else schirmNullen();
    if (b.umfang != e.umfang && b.stehen()) speichern();
    // Der Versatz der Taster übersteht das Ausschalten
    if (b.versatzBekannt && (!e.versatzDa || e.versatzUm != b.versatzUm) && b.stehen()) speichern();
  }
}
