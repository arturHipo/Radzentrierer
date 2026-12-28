// Prüft Bewegung und Ablauf am PC: make test
#include <cstdio>
#include <cstdlib>
#include "../src/bedienung.h"
Sperre::Sperre() : alt(0) {}
Sperre::~Sperre() {}
static int fehler = 0;
#define PRUEFE(x) do { if (!(x)) { printf("FEHLER Zeile %d: %s\n", __LINE__, #x); fehler++; } } while (0)
static Achse S(SEITE_SCHRITTE_JE_MM, SEITE_TEMPO, SEITE_BESCHL), H(HOEHE_SCHRITTE_JE_MM, HOEHE_TEMPO, HOEHE_BESCHL);
static Antasten T(S);
static Achse R(RAD_JE_MM, RAD_TEMPO, RAD_BESCHL);
static Bedienung B(S, H, T, R);
static int32_t radEcht = 0;
static const int32_t UMFANG = 51520;  // wahre Motorschritte je Radumdrehung
static uint32_t uhr = 0;
// Nachgebildete Felge und Bolzen. Alle Längen in mm.
static int32_t echt = 0;  // wirklich gefahrene Schritte, unabhängig vom Zählerstand
struct Aufbau {
  bool rad = false, kabelR = true, kabelL = true, fingerR = false, fingerL = false;
  bool motor = false;  // Rad hängt am Motor, sonst gilt lage
  double form(double grad) const { return 0.3 + 0.4 * __builtin_sin(grad * 0.0174533 + 1); }
  double lage = 0, halb = 11, versatzR = 0.15, versatzL = -0.10, start = 0;  // start: Stellung beim Einschalten
  double hebR = 0.2, hebL = 0.3;  // so weit muss der Bolzen einrücken, bis der Schalter umschaltet
  double arm() const { return echt / 80.0 + start; }
  bool r() const { double h = rad ? lage + halb - (arm() + versatzR) : -(2 * arm() + versatzR + versatzL); return !(kabelR && (fingerR || h > hebR)); }
  // Ohne Rad gibt die rechte, weichere Feder zuerst nach, die linke 1 mm später
  bool l() const { double h = rad ? halb - lage - (arm() + versatzL) : -(2 * arm() + versatzR + versatzL) - 1; return !(kabelL && (fingerL || h > hebL)); }
};
static Aufbau A;
static uint32_t prell = 0;
static int32_t minS = 0, maxS = 0, minH = 0, maxH = 0;
static void lauf(int ms) {
  while (ms--) {
    for (int k = 0; k < 10; k++) {
      echt += S.tick(); radEcht += R.tick(); H.tick();
      if (S.istUm() < minS) minS = S.istUm();
      if (S.istUm() > maxS) maxS = S.istUm();
      if (H.istUm() < minH) minH = H.istUm();
      if (H.istUm() > maxH) maxH = H.istUm();
    }
    static bool ar = true, al = true;
    bool r = A.r(), l = A.l();
    if (r != ar || l != al) { ar = r; al = l; prell = 3; }  // 3 ms Prellen
    if (prell) { prell--; if (prell == 1) { r = !r; } }
    T.takt(r, l);
    if (A.motor) A.lage = A.form(radEcht * 360.0 / UMFANG);
    S.regeln(); H.regeln(); R.regeln(); B.pflegen(uhr++);
  }
}
static void hinein() {  // Schalter prüfen wie beim Einschalten
  A.fingerR = true; lauf(100); PRUEFE(B.gedrueckt(0) && !B.gedrueckt(1)); A.fingerR = false; lauf(100);
  PRUEFE(B.zustand() == Bedienung::TASTER);
  A.fingerL = true; lauf(100); A.fingerL = false; lauf(100);
}
static void pruefeAntasten() {
  A.start = 8.37;  // unbekannte Ausgangslage
  T.t[0].lerne(true); T.t[1].lerne(true);
  B.beginneReihe(8); B.messePunkt(); PRUEFE(B.zustand() == Bedienung::TASTER);
  hinein(); PRUEFE(B.zustand() == Bedienung::NULL_SEITE && B.tasterDa());
  // Abgerissenes Kabel links: umkehren und melden
  A.kabelL = false; B.nullAntasten(); lauf(9000);
  PRUEFE(B.meldung() == Antasten::NUR_RECHTS && B.zustand() == Bedienung::NULL_SEITE && !B.faehrt());
  A.kabelL = true;
  // Mitten im Antasten anhalten, danach geht es weiter
  B.nullAntasten(); lauf(500); B.halt(); lauf(200); PRUEFE(B.meldung() == Antasten::ABGEBROCHEN && B.stehen());
  B.nullAntasten(); lauf(20000);
  PRUEFE(B.zustand() == Bedienung::NULL_HOEHE && S.istUm() == 27000);
  double wahr = A.arm(); printf("Nullen: Bolzen stehen bei %.2f mm\n", wahr); PRUEFE(wahr > 25.5 && wahr < 27.05);
  B.istNull(); PRUEFE(B.zustand() == Bedienung::MESSEN);
  // Eine Umdrehung, Felge 0,3 mm rechts der Mitte, Schlag 0,4 mm hin und her
  A.rad = true; B.zurWahl(); B.beginneReihe(28);
  double soll[28], fehlerMax = 0;
  auto runde = [&](double mitte, int dreh) {
    for (int i = 0; i < 28; i++) {
      A.lage = mitte + (soll[i] = dreh * (0.4 * __builtin_sin(i * 0.2244 + 1) + (i == 9 ? 0.15 : 0)));
      B.messePunkt(); PRUEFE(B.faehrt()); lauf(8000); PRUEFE(B.meldung() == Antasten::GUT && !B.faehrt());
    }
  };
  B.messePunkt(); A.lage = 0; lauf(8000); B.punktZurueck(); PRUEFE(B.reihe().stand == 0);  // Punkt verwerfen
  runde(0.3, 1);
  PRUEFE(B.zustand() == Bedienung::ERGEBNIS && B.reihe().stand == 28);
  double m = 0; for (double x : soll) m += x / 28;
  for (int i = 0; i < 28; i++) { double f = B.reihe().abweichung(i) / 1000.0 - (soll[i] - m); if (f < 0) f = -f; if (f > fehlerMax) fehlerMax = f; }
  printf("Schlag: groesster Rechenfehler %.4f mm\n", fehlerMax); PRUEFE(fehlerMax < 0.02);
  PRUEFE(!B.versatzBekannt);
  B.beginneGewendet(); runde(-0.3, -1);
  double wo = 0.3 + m;
  printf("Mitte: gemessen %d um, wahr %.0f um, Versatz %d um\n", (int)B.aussermitte(), wo * 1000, B.versatzUm);
  PRUEFE(B.versatzBekannt && B.aussermitte() > wo * 1000 - 20 && B.aussermitte() < wo * 1000 + 20);
  // Kabel reißt beim Messen: nach höchstens 4 mm Federweg wieder auf
  B.beginneReihe(8); A.kabelR = false; B.messePunkt(); lauf(9000);
  PRUEFE(B.meldung() == Antasten::NUR_LINKS && B.reihe().stand == 0 && !B.faehrt()); A.kabelR = true;
  // Kein Rad: bei Null umkehren
  A.rad = false; A.start += 3; B.messePunkt(); lauf(15000); PRUEFE(B.meldung() == Antasten::KEIN_KONTAKT); A.start -= 3;
  // Im Kontakt angehalten: der nächste Tipp öffnet erst
  A.rad = true; A.lage = 2; B.messePunkt(); while (!B.gedrueckt(0)) lauf(1);
  B.halt(); lauf(100); B.messePunkt(); lauf(5000); PRUEFE(B.meldung() == Antasten::HAENGT && !B.gedrueckt(0));
  B.messePunkt(); lauf(8000); PRUEFE(B.meldung() == Antasten::GUT && B.reihe().stand == 1);
  // Radantrieb einlernen: Marke beim Vorbeilaufen antippen, 60 Schritte zu spät, dann fein zurück
  A.motor = true; radEcht = 0;
  B.messeRundum(); PRUEFE(!B.faehrt());  // ohne Umfang gesperrt
  B.zumLernen(); PRUEFE(B.zustand() == Bedienung::LERNEN && !B.radHaelt()); lauf(5000);
  B.lernStart(); PRUEFE(B.radHaelt()); while (radEcht < UMFANG + 60) lauf(1);
  B.lernDa(); PRUEFE(!B.lernFertig()); lauf(2000); PRUEFE(radEcht < UMFANG + 80);
  B.lernFein(-1); lauf(500); PRUEFE(B.lernFertig() && B.zustand() == Bedienung::REIHE && !B.radHaelt());
  printf("Umfang gelernt: %d statt %d Schritte\n", (int)B.umfang, (int)UMFANG); PRUEFE(__builtin_abs(B.umfang - UMFANG) < 60);
  B.zuMessen(); lauf(3000); B.zurWahl(); B.beginneReihe(28);
  int32_t ab = radEcht; int ms = 0; B.messeRundum();
  while (B.faehrt() && ms < 200000) { lauf(1); ms++; }
  printf("Selbsttaetige Umdrehung: %d s\n", ms / 1000);
  PRUEFE(B.zustand() == Bedienung::ERGEBNIS && B.reihe().stand == 28 && !B.radHaelt() && __builtin_abs(radEcht - ab - UMFANG) < 60);
  for (int i = 0; i < 28; i++) { double f = B.reihe().abweichung(i) / 1000.0 - 0.4 * __builtin_sin((ab * 360.0 / UMFANG + i * 360.0 / 28) * 0.0174533 + 1); PRUEFE(f < 0.02 && f > -0.02); }
  // Unterwegs anhalten: alles steht, das Rad ist wieder frei
  B.beginneReihe(8); B.messeRundum(); lauf(3500); B.halt(); lauf(1500);
  PRUEFE(!B.radHaelt() && B.stehen() && B.zustand() == Bedienung::REIHE); ab = radEcht; lauf(3000); PRUEFE(radEcht == ab);
  // Kabel reißt: Umdrehung bricht ab
  A.kabelL = false; B.messeRundum(); lauf(12000); PRUEFE(B.meldung() == Antasten::NUR_RECHTS && !B.automatisch() && !B.faehrt()); A.kabelL = true;
  // Felge streift beim Drehen: Motor hält, Bolzen gehen auf
  B.messeRundum(); while (!R.schritte()) lauf(1);
  A.fingerR = true; lauf(20); PRUEFE(!B.automatisch()); lauf(700); ab = radEcht; lauf(500); PRUEFE(radEcht == ab && B.meldung() == Antasten::STREIFT);
  A.fingerR = false; lauf(4000); PRUEFE(S.istUm() == 27000);
  // Marke verpasst: nach spätestens 66000 Schritten steht das Rad
  B.zumLernen(); lauf(3000); B.lernStart(); lauf(40000); PRUEFE(B.lernSchritt() == 2 && R.schritte() == RAD_MAX); B.lernEnde();
  A.motor = false; A.lage = 0;
  B.zuMessen(); lauf(5000); PRUEFE(B.zustand() == Bedienung::MESSEN && S.istUm() == 27000 && !B.faehrt());
  B.neuNullen(); PRUEFE(B.zustand() == Bedienung::NULL_SEITE);
}
int main() {
  minS = -1000000;
  pruefeAntasten();
  A.rad = false; A.start = 100; lauf(300);  // ab hier von Hand, Schalter ruhen
  { S.hierIstNull(); H.hierIstNull(); B.halt(); }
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
