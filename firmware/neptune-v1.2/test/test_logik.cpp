// Prüft Bewegung und Ablauf am PC: make test
#include <cstdio>
#include <cstdlib>
#include "../src/bedienung.h"
Sperre::Sperre() : alt(0) {}
Sperre::~Sperre() {}
static int fehler = 0;
#define PRUEFE(x) do { if (!(x)) { printf("FEHLER Zeile %d: %s\n", __LINE__, #x); fehler++; } } while (0)
static Achse S(SEITE_SCHRITTE_JE_MM, SEITE_TEMPO, SEITE_BESCHL), H(HOEHE_SCHRITTE_JE_MM, HOEHE_TEMPO, HOEHE_BESCHL);
static Bedienung B(S, H);
static int32_t minS = 0, maxS = 0, minH = 0, maxH = 0;
static void lauf(int ms) {
  while (ms--) {
    for (int k = 0; k < 10; k++) {
      S.tick(); H.tick();
      if (S.istUm() < minS) minS = S.istUm();
      if (S.istUm() > maxS) maxS = S.istUm();
      if (H.istUm() < minH) minH = H.istUm();
      if (H.istUm() > maxH) maxH = H.istUm();
    }
    S.regeln(); H.regeln(); B.pflegen();
  }
}
int main() {
  B.setzeMarke(); B.parkenOderAnfahren(); PRUEFE(!B.faehrt() && !B.hatMarke(0));  // vor dem Nullen gesperrt
  B.schritt(-1); lauf(300); PRUEFE(S.istUm() == -100);
  B.istNull(); minS = maxS = 0; lauf(4000);
  PRUEFE(S.istUm() == 27000 && minS == 0 && maxS == 27000);
  B.schritt(-1); lauf(1000); PRUEFE(H.istUm() == -1000);
  B.istNull(); minH = maxH = 0; PRUEFE(H.istUm() == 0 && B.zustand() == Bedienung::MESSEN);
  B.schritt(1); lauf(300); PRUEFE(S.istUm() == 27000);  // Grenze hält
  B.waehleStufe(0);
  for (int i = 0; i < 50; i++) { B.schritt(-1); lauf(100); }
  PRUEFE(S.istUm() == 26000);  // 50 x 0,02 mm ohne Rundungsfehler
  B.setzeMarke(); PRUEFE(B.zurMarke(0) == 0);
  B.parkenOderAnfahren(); lauf(100); B.halt(); lauf(300); PRUEFE(!B.faehrt() && B.stehen() && S.istUm() < 27000);
  B.parkenOderAnfahren(); lauf(2000); PRUEFE(B.geparkt(0));
  B.waehleAchse(HOEHE); B.waehleStufe(2);
  for (int i = 0; i < 90; i++) { B.schritt(1); lauf(400); }
  PRUEFE(H.istUm() == 71000);
  B.setzeMarke(); B.parkenOderAnfahren(); lauf(15000); PRUEFE(H.istUm() == 0);
  B.parkenOderAnfahren(); lauf(15000); PRUEFE(H.istUm() == 70000);
  srand(1);
  for (int i = 0; i < 20000; i++) {
    int r = rand() % 12;
    if (r < 8) B.schritt(rand() % 2 ? 1 : -1);
    else if (r == 8) B.parkenOderAnfahren();
    else if (r == 9) B.halt();
    else if (r == 10) B.waehleAchse(rand() % 2);
    else B.waehleStufe(rand() % 3);
    lauf(rand() % 200);
  }
  lauf(20000);
  PRUEFE(B.stehen() && minS >= 0 && maxS <= 27000 && minH >= 0 && maxH <= 71000);
  if (fehler) printf("%d Fehler\n", fehler); else puts("Alles bestanden");
  return fehler != 0;
}
