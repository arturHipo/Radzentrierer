# Radzentrierständer auf dem Neptune-2-Mainboard

Firmware für das ZNP Robin Nano **V1.2** (STM32F103) mit dem originalen Touchdisplay.
Diese Fassung tastet die Felge mit zwei Endschaltern an und kann das Rad mit einem dritten Motor drehen.
Sie läuft auch ohne diesen Motor. Ältere Fassungen: `neptune-v1.2-taster` (nur Endschalter) und `neptune-v1.2`.
Sie läuft bisher nur auf einem nachgebildeten Board am PC, noch nicht auf echter Hardware.

## Anschließen

| Bauteil | Anschluss am Board | Hinweis |
|---|---|---|
| Motor für die Tastbolzen (Riemen) | X | 80 Schritte je mm |
| Motor für den Messkopf (Spindel) | Z | 400 Schritte je mm, Laufrichtung wie im Drucker |
| Motor für den Radantrieb | Y | nur mit Radantrieb, stromlos außer beim selbsttätigen Drehen |
| Endschalter rechter Tastarm | X-Endschalter | Modul mit dem originalen Kabel, Reihenfolge S, G, V prüfen |
| Endschalter linker Tastarm | Y-Endschalter | wie rechts |
| Touchdisplay | originales Flachkabel | |
| Lüfter für die Treiber, 24 V | FAN | läuft dauernd |
| Netzteil 24 V | Eingang wie im Drucker, über XT60 | Plus und Minus prüfen, Sicherung 5 A träge |

Rechts und links gelten vom Display aus gesehen. Der dritte Endschalter (Z) bleibt frei.
Heizbett, Düse und Temperaturfühler bleiben ab. Die Firmware hält die Heizausgänge aus.

**Netzspannung:** Das geschlossene Netzteil des Druckers (Kaltgerätebuchse, Schalter und Sicherung eingebaut) bleibt zu.
Vor dem ersten Einstecken prüfen, ob es einen Umschalter für die Spannung hat. Er muss auf 230 V stehen.
Nur mit einem Netzkabel mit Schutzkontakt an einer geerdeten Steckdose betreiben.
**24 V:** In die Plusleitung nahe am Netzteil gehört eine träge 5-A-Sicherung, Kabel ab 1 mm². Plus und Minus am
XT60-Stecker messen, bevor er am Mainboard steckt.
**Endschalter-Module:** Drei Adern, 5 V (V), Masse (G) und Signal (S). Die Reihenfolge am Modul mit der Beschriftung am
Mainboard vergleichen. Sind V und G vertauscht, gibt es einen Kurzschluss. Gedrückt leuchtet die LED am Modul.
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

1. Rad heraus. Beide Kuppen kurz mit dem Finger nach außen drücken, damit die Firmware beide Schalter prüfen kann.
   Mit `Zu` und `Auf` die Laufrichtung prüfen, dann `Nullen`. Die Bolzen fahren zusammen, bis beide Schalter melden,
   und öffnen sich. Ohne Endschalter: Bolzen schließen, bis sich die Kuppen gerade berühren, dann `Das ist Null`.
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

## Seitenschlag antasten

Zuerst den Messkopf so hoch fahren, dass die Kuppen die Bremsflanke treffen. Dann `Schlag` antippen.

1. Zahl der Punkte wählen. 8 geben einen Überblick, zum Zentrieren ist ein Punkt je Speiche besser.
2. Am Ventil beginnen, Rad loslassen, `Messen` tippen. Die Bolzen fahren an die Felge und danach wieder 2 mm auf.
3. Rad von Hand zum nächsten Punkt drehen und wieder `Messen`. Nie drehen, solange die Bolzen anliegen.
4. Am Ende stehen der Seitenschlag und die beiden größten Abweichungen mit Punkt und Richtung da.
   Balken nach oben heißt rechts, nach unten links.

**Mitte prüfen:** Die beiden Schalter lösen nie genau gleich aus. Dieser Versatz stört den Seitenschlag nicht, wohl aber
die Aussage, ob die Felge mittig sitzt. Darum einmal `Wenden`: Rad umgedreht einlegen und noch einmal rundum messen.
Danach ist der Versatz gespeichert. Nach Arbeiten an Schaltern oder Kuppen wiederholen.

Meldet nur eine Seite, kehrt der Motor nach höchstens 4 mm Federweg um und zeigt die Seite an, die fehlt.
Eine Berührung des Displays hält jede Fahrt an.

Erwartete Genauigkeit: rund ±0,05 mm. Das ist geschätzt aus der üblichen Streuung einfacher Mikroschalter und dem
Federdruck auf die Felge, nicht gemessen. Prüfen: denselben Punkt zehnmal messen, ohne das Rad zu drehen.

## Rad mit dem Motor drehen

1. Rolle an die Felge klappen, Punktzahl wählen und `Motor` tippen.
2. Beim ersten Mal lernt die Firmware den Radumfang: Marke auf die Felge kleben, ihre Stelle merken, `Rad drehen`.
   Sobald die Marke wieder da ist, tippen, mit `-` und `+` genau stellen und `Passt`. Der Wert bleibt gespeichert.
3. Danach läuft eine ganze Umdrehung von allein, das Rad steht am Ende wieder am Anfang. 28 Punkte dauern knapp 2 Minuten.

Bei einem anderen Rad in der Punktwahl `Anderes Rad` tippen und neu lernen.
Jede Berührung hält an, beim Einlernen die Taste `Halt`. Streift die Felge unterwegs einen Bolzen, hält der Motor von selbst.
Rutscht die Rolle, stimmen die Punkte nicht mehr: Lauffläche und Felge entfetten oder den Bock höher setzen.
Zum Drehen von Hand ist der Motor stromlos. Ganz frei läuft das Rad mit abgeklappter Rolle.
Gezählt wird in Drehrichtung der Rolle. Wer von Hand vergleichen will, dreht in dieselbe Richtung.

Hände, lose Ärmel und Haare gehören nicht zwischen Rolle, Felge und Speichen, solange der Motor dreht.

## Auflösung

Ein Schritt der Bolzen ist 0,0125 mm. Wie genau der Ständer wirklich misst, bestimmen Spiel und Steifigkeit.
Das zeigt erst der Aufbau.

Ausgeschaltet kann der Messkopf langsam absinken, weil die Spindel steil ist. Vor dem Ausschalten `Senken`.

## Ändern

`src/einstellungen.h` enthält Schritte je mm, Wege und Tempo. Bauen mit `make` (siehe `Makefile`), prüfen mit
`make test` und `python3 test/emulator.py elegoo.bin bilder`.

Pinbelegung nach Marlin und Klipper, Startwerte des Displays nach der Werksfirmware V1.0.4.
