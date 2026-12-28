// Bildschirm: Texte, Tasten, Berührung. Gezeichnet wird nur, was sich geändert hat.
#pragma once
#include <stdint.h>

enum Farbe : uint16_t {  // RGB565
  HINTERGRUND = 0x10C3, FELD = 0x1945, TASTE = 0x2A69, PETROL = 0x1BD0, ORANGE = 0xF465,
  WEISS = 0xFFFF, GRAU = 0x9D15, SCHWARZ = 0x0000, ROT = 0xC986
};
enum Satz : uint8_t { LINKS, MITTE, RECHTS };
struct Schrift;
extern const Schrift &F_KLEIN, &F_MITTEL, &F_GROSS;

void uiTakt();                     // einmal je Durchlauf: Berührung abfragen
void neuerSchirm();                // alles löschen und neu zeichnen
bool angetippt();                  // irgendwo neu berührt
bool angetipptIn(uint16_t x, uint16_t y, uint16_t b, uint16_t h);
void beruehrungVerbrauchen();      // diese Berührung löst nichts mehr aus

void flaeche(uint16_t x, uint16_t y, uint16_t b, uint16_t h, uint16_t farbe);
// Kasten mit einer Textzeile. Der Platz links oben kennzeichnet das Element.
void text(uint16_t x, uint16_t y, uint16_t b, uint16_t h, const char *t, const Schrift &s,
          uint16_t farbe, uint16_t grund, Satz satz = LINKS);
// Taste. Liefert true beim Antippen, mit "wiederholen" auch fortlaufend beim Halten.
bool taste(uint16_t x, uint16_t y, uint16_t b, uint16_t h, const char *t, uint16_t grund = TASTE,
           bool wiederholen = false, const char *zweite = nullptr);

struct Kalibrierung { float a[6]; };
extern Kalibrierung kal;
void kalibrieren();                // fragt vier Kreuze ab und setzt kal
