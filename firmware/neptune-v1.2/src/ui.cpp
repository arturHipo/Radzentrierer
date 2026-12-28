#include "ui.h"
#include "board.h"
#include "schrift.h"

const Schrift &F_KLEIN = KLEIN, &F_MITTEL = MITTEL, &F_GROSS = GROSS;
Kalibrierung kal;

static uint16_t zeile[480];

// ---------- Berührung ----------
static bool gedrueckt = false, neu = false, verbraucht = false;
static int32_t tx, ty;
static uint32_t seit, naechste;

void uiTakt() {
  static uint8_t gleich = 0;
  static uint32_t letzte = 0;
  neu = false;
  if (ms() - letzte < 10) return;
  letzte = ms();
  int32_t rx, ry;
  bool da = touchRoh(rx, ry);
  if (da == gedrueckt) { gleich = 0; return; }
  if (++gleich < 3) return;  // erst nach drei gleichen Messungen glauben
  gleich = 0;
  gedrueckt = da;
  if (!da) return;
  tx = (int32_t)(kal.a[0] * rx + kal.a[1] * ry + kal.a[2]);
  ty = (int32_t)(kal.a[3] * rx + kal.a[4] * ry + kal.a[5]);
  neu = true;
  verbraucht = false;
  seit = ms();
  naechste = seit + 400;
}
bool angetippt() { return neu && !verbraucht; }
bool angetipptIn(uint16_t x, uint16_t y, uint16_t b, uint16_t h) {
  return angetippt() && tx >= x && ty >= y && tx < x + b && ty < y + h;
}
void beruehrungVerbrauchen() { verbraucht = true; }

// ---------- Zeichnen ----------
static uint32_t merker[24][2];  // Ort und Inhalt der gezeichneten Elemente
static uint8_t merkerZahl = 0;

static bool geaendert(uint16_t x, uint16_t y, const char *t, uint32_t extra) {
  uint32_t h = 2166136261u ^ extra;
  for (; *t; t++) h = (h ^ (uint8_t)*t) * 16777619u;
  uint32_t ort = (uint32_t)x << 16 | y;
  for (uint8_t i = 0; i < merkerZahl; i++)
    if (merker[i][0] == ort) {
      if (merker[i][1] == h) return false;
      merker[i][1] = h;
      return true;
    }
  if (merkerZahl < 24) { merker[merkerZahl][0] = ort; merker[merkerZahl++][1] = h; }
  return true;
}

void flaeche(uint16_t x, uint16_t y, uint16_t b, uint16_t h, uint16_t farbe) {
  for (uint16_t i = 0; i < b; i++) zeile[i] = farbe;
  lcdFenster(x, y, b, h);
  while (h--) lcdPunkte(zeile, b);
}
void neuerSchirm() {
  merkerZahl = 0;
  flaeche(0, 0, 480, 320, HINTERGRUND);
}

static uint16_t utf8(const char *&t) {
  uint8_t c = *t++;
  if (c < 0x80) return c;
  return (c & 0x1F) << 6 | (*t++ & 0x3F);
}
static const Zeichen *finde(const Schrift &s, uint16_t code) {
  for (uint16_t i = 0; i < s.anzahl; i++) if (s.zeichen[i].code == code) return &s.zeichen[i];
  return nullptr;
}
static uint16_t breite(const Schrift &s, const char *t) {
  uint16_t b = 0;
  while (*t) { const Zeichen *z = finde(s, utf8(t)); if (z) b += z->breite; }
  return b;
}
static uint16_t mische(uint16_t vorn, uint16_t hinten, uint8_t a) {  // a = 0..15
  uint32_t r = ((vorn >> 11) * a + (hinten >> 11) * (15 - a)) / 15;
  uint32_t g = ((vorn >> 5 & 63) * a + (hinten >> 5 & 63) * (15 - a)) / 15;
  uint32_t b = ((vorn & 31) * a + (hinten & 31) * (15 - a)) / 15;
  return r << 11 | g << 5 | b;
}
// Legt eine Rasterzeile des Textes in den Zeilenpuffer
static void textZeile(const Schrift &s, const char *t, int16_t x, int16_t reihe, uint16_t b, uint16_t farbe) {
  if (reihe < 0 || reihe >= s.hoehe) return;
  while (*t) {
    const Zeichen *z = finde(s, utf8(t));
    if (!z) continue;
    uint32_t n = (uint32_t)reihe * z->breite;
    for (uint8_t i = 0; i < z->breite; i++, n++, x++) {
      uint8_t p = s.punkte[z->ab + n / 2];
      uint8_t a = n & 1 ? p & 15 : p >> 4;
      if (a && x >= 0 && x < b) zeile[x] = mische(farbe, zeile[x], a);
    }
  }
}
static int16_t anfang(const Schrift &s, const char *t, uint16_t b, Satz satz) {
  int16_t frei = b - breite(s, t);
  return satz == LINKS ? 0 : satz == RECHTS ? frei : frei / 2;
}

void text(uint16_t x, uint16_t y, uint16_t b, uint16_t h, const char *t, const Schrift &s,
          uint16_t farbe, uint16_t grund, Satz satz) {
  if (!geaendert(x, y, t, (uint32_t)farbe << 16 | grund)) return;
  int16_t x0 = anfang(s, t, b, satz), y0 = (h - s.hoehe) / 2;
  lcdFenster(x, y, b, h);
  for (uint16_t r = 0; r < h; r++) {
    for (uint16_t i = 0; i < b; i++) zeile[i] = grund;
    textZeile(s, t, x0, r - y0, b, farbe);
    lcdPunkte(zeile, b);
  }
}

bool taste(uint16_t x, uint16_t y, uint16_t b, uint16_t h, const char *t, uint16_t grund,
           bool wiederholen, const char *zweite) {
  uint32_t extra = grund;
  for (const char *q = zweite; q && *q; q++) extra = extra * 31 + (uint8_t)*q;
  if (geaendert(x, y, t, extra)) {
    int16_t xa = anfang(MITTEL, t, b, MITTE), ya = (h - MITTEL.hoehe) / 2, xz = 0, yz = 0;
    if (zweite) {
      ya -= KLEIN.hoehe / 2;
      yz = ya + MITTEL.hoehe;
      xz = anfang(KLEIN, zweite, b, MITTE);
    }
    lcdFenster(x, y, b, h);
    for (uint16_t r = 0; r < h; r++) {
      static const uint8_t RUND[6] = {6, 4, 3, 2, 1, 1};
      uint16_t rand = r < 6 ? RUND[r] : h - 1 - r < 6 ? RUND[h - 1 - r] : 0;
      for (uint16_t i = 0; i < b; i++) zeile[i] = i < rand || i >= b - rand ? (uint16_t)HINTERGRUND : grund;
      textZeile(MITTEL, t, xa, r - ya, b, WEISS);
      if (zweite) textZeile(KLEIN, zweite, xz, r - yz, b, WEISS);
      lcdPunkte(zeile, b);
    }
  }
  if (!gedrueckt || verbraucht || tx < x || ty < y || tx >= x + b || ty >= y + h) return false;
  if (neu) return true;
  if (wiederholen && (int32_t)(ms() - naechste) >= 0) {
    naechste = ms() + 60;
    return true;
  }
  return false;
}

// ---------- Kalibrieren ----------
static void kreuz(uint16_t x, uint16_t y, uint16_t farbe) {
  flaeche(x - 14, y - 1, 29, 3, farbe);
  flaeche(x - 1, y - 14, 3, 29, farbe);
}
static void loslassen() {
  for (uint8_t frei = 0; frei < 10; warte(10)) { int32_t a, b; frei = touchRoh(a, b) ? 0 : frei + 1; }
}
static void messen(float &x, float &y) {
  int32_t sx = 0, sy = 0;
  for (uint8_t n = 0; n < 20; warte(10)) {
    int32_t a, b;
    if (!touchRoh(a, b)) { n = 0; sx = sy = 0; continue; }
    if (n >= 4) { sx += a; sy += b; }  // die ersten Werte sind unruhig
    n++;
  }
  x = sx / 16.0f; y = sy / 16.0f;
}
void kalibrieren() {
  static const uint16_t P[4][2] = {{40, 40}, {440, 160}, {240, 280}, {120, 200}};
  const char *hinweis = "Kreuz mit einem spitzen Stift antippen";
  for (;;) {
    float r[4][2];
    neuerSchirm();
    text(60, 90, 360, 40, hinweis, KLEIN, WEISS, HINTERGRUND, MITTE);
    loslassen();
    for (uint8_t i = 0; i < 4; i++) {
      kreuz(P[i][0], P[i][1], ORANGE);
      messen(r[i][0], r[i][1]);
      kreuz(P[i][0], P[i][1], HINTERGRUND);
      loslassen();
    }
    float x1 = r[1][0] - r[0][0], y1 = r[1][1] - r[0][1], x2 = r[2][0] - r[0][0], y2 = r[2][1] - r[0][1];
    float det = x1 * y2 - x2 * y1;
    if (det > 100000 || det < -100000) {
      Kalibrierung k;
      float ex = 0, ey = 0;
      for (uint8_t c = 0; c < 2; c++) {
        float d1 = (float)P[1][c] - P[0][c], d2 = (float)P[2][c] - P[0][c];
        float *a = k.a + 3 * c;
        a[0] = (d1 * y2 - d2 * y1) / det;
        a[1] = (d2 * x1 - d1 * x2) / det;
        a[2] = P[0][c] - a[0] * r[0][0] - a[1] * r[0][1];
        (c ? ey : ex) = a[0] * r[3][0] + a[1] * r[3][1] + a[2] - P[3][c];
      }
      if (ex > -15 && ex < 15 && ey > -15 && ey < 15) { kal = k; return; }  // viertes Kreuz als Probe
    }
    hinweis = "Ungenau, bitte noch einmal";
  }
}
