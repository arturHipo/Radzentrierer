// Hardware des ZNP Robin Nano V1.2 (STM32F103VET6)
#pragma once
#include <stdint.h>

void boardStart();             // Takt, Pins, Schritt-Takt
void motorenEin();
void radMotor(bool ein);     // dritter Motor, sonst stromlos
uint32_t ms();
void warte(uint32_t dauer);
void umkehren(bool seite, bool hoehe);
void tasterLernen();         // jetzigen Zustand der Endschalter als Ruhe merken

// Berührung: liefert true und Rohwerte 0..4095
bool touchRoh(int32_t &x, int32_t &y);

// Einstellungen in der letzten Flash-Seite. Nur aufrufen, wenn die Motoren stehen.
void flashSchreiben(const void *daten, uint16_t bytes);
const void *flashLesen();

// Display 480 x 320
void lcdStart(bool drehen, bool spiegeln);
void lcdFenster(uint16_t x, uint16_t y, uint16_t b, uint16_t h);
void lcdPunkte(const uint16_t *p, uint32_t n);
extern uint16_t lcdKennung;
