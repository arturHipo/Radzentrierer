# Radzentrierständer auf dem Neptune-2-Mainboard

Firmware für das ZNP Robin Nano **V1.2** (STM32F103) mit dem originalen Touchdisplay.
Sie läuft bisher nur auf einem nachgebildeten Board am PC, noch nicht auf echter Hardware.

## Anschließen

| Bauteil | Anschluss am Board | Hinweis |
|---|---|---|
| Motor für die Tastbolzen (Riemen) | X | 80 Schritte je mm |
| Motor für den Messkopf (Spindel) | Z | 400 Schritte je mm, Laufrichtung wie im Drucker |
| Touchdisplay | originales Flachkabel | |
| Lüfter für die Treiber, 24 V | FAN | läuft dauernd |
| Netzteil 24 V | Eingang wie im Drucker, über XT60 | Plus und Minus prüfen, Sicherung 5 A träge |

Heizbett, Düse, Temperaturfühler und Endschalter bleiben ab. Die Firmware hält die Heizausgänge aus.

**Netzspannung:** Das geschlossene Netzteil des Druckers (Kaltgerätebuchse, Schalter und Sicherung eingebaut) bleibt zu.
Vor dem ersten Einstecken prüfen, ob es einen Umschalter für die Spannung hat. Er muss auf 230 V stehen.
Nur mit einem Netzkabel mit Schutzkontakt an einer geerdeten Steckdose betreiben.
**24 V:** In die Plusleitung nahe am Netzteil gehört eine träge 5-A-Sicherung, Kabel ab 1 mm². Plus und Minus am
XT60-Stecker messen, bevor er am Mainboard steckt.
Motorstecker nie unter Spannung ziehen, das zerstört die Treiber.

## Aufspielen

1. `elegoo.bin` ins oberste Verzeichnis einer mit FAT32 formatierten SD-Karte kopieren, keine anderen Dateien.
2. Board ausschalten, Karte einstecken, einschalten und etwa eine halbe Minute warten.
3. Es erscheint ein Kreuz zum Einstellen des Touchdisplays. Vier Kreuze mit einem spitzen Stift antippen.

Nur für V1.2. Die Version steht auf der Platine. Das V1.3 hat einen anderen Prozessor.

Zurück zum Drucker: die Werksfirmware `V1.0.4/elegoo.bin` aus dem Ordner `ZNP_Robin_Nano_V1.2 Firmware` von
https://github.com/NARUTOfzr/ZNP-Robin-Nano-V1.2-V1.3 genauso aufspielen.

## Erster Test auf dem Tisch, ohne Mechanik

1. Nur Board und Display anschließen. Bild und Touch prüfen.
   Steht das Bild kopf oder ist es spiegelverkehrt: im Menü (Taste rechts in der Mitte) `Bild drehen` oder `Bild spiegeln`.
2. Ausschalten, beide Motoren lose anstecken, einschalten.
3. `1 mm` wählen und `Auf` tippen. Der X-Motor dreht 9 Grad, der Z-Motor 45 Grad.
4. Nach 10 Minuten Motoren und Treiber fühlen. Handwarm bis heiß ist normal, über etwa 60 °C braucht es den Lüfter.

## Bedienen

Nach jedem Einschalten wird genullt, weil die Motoren ihre Stellung nicht speichern:

1. Rad heraus. Bolzen schließen, bis sich die Kappen gerade berühren, dann `Das ist Null`. Die Bolzen öffnen sich.
2. Messkopf nach unten fahren, bis die Mutter 1 bis 2 mm über der Kupplung steht, dann `Das ist Null`.
   Nicht aufsetzen lassen, die Spindel drückt kräftig.

Öffnen die Bolzen bei `Zu` oder steigt der Kopf bei `Ab`: im Menü den Motor auf `umgekehrt` stellen.

Messen:

- Oben auf `Seite` oder `Höhe` tippen, um die Achse zu wählen. `Seite` ist der Weg eines Bolzens ab der Mitte.
- `Zu`, `Auf`, `Ab` fahren um die gewählte Schrittweite. Halten fährt weiter.
- `Marke` merkt sich die Stellung, etwa beim ersten Schleifen. Darunter steht danach der Abstand zur Marke.
- **Seitenschlag:** Bolzen zustellen, bis die Felge an einer Stelle schleift, `Marke` setzen. Weiter zustellen, bis sie
  rundum schleift. Der Abstand zur Marke ist der Seitenschlag. Der Höhenschlag geht mit dem Messkopf genauso.
- Die Felge steht mittig, wenn sie links und rechts bei derselben Bolzenstellung schleift.
- `Öffnen` fährt die Bolzen ganz auf, `Senken` den Kopf ganz ab. Danach fährt `Heran` wieder bis 1 mm vor die Marke.
  Während dieser Fahrt hält jede Berührung an.

Ein Schritt der Bolzen ist 0,0125 mm. Wie genau der Ständer wirklich misst, bestimmen Spiel und Steifigkeit.
Das zeigt erst der Aufbau.

Ausgeschaltet kann der Messkopf langsam absinken, weil die Spindel steil ist. Vor dem Ausschalten `Senken`.

## Ändern

`src/einstellungen.h` enthält Schritte je mm, Wege und Tempo. Bauen mit `make` (siehe `Makefile`), prüfen mit
`make test` und `python3 test/emulator.py elegoo.bin bilder`.

Pinbelegung nach Marlin und Klipper, Startwerte des Displays nach der Werksfirmware V1.0.4.
