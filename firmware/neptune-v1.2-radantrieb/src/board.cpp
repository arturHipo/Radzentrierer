#include "board.h"
#include "stm32f1xx.h"
#include "achse.h"
#include "bedienung.h"

extern Achse seite, hoehe, rad;
extern Antasten tasten;

// Pins nach Marlin (pins_MKS_ROBIN_NANO_common.h) und Klipper (printer-elegoo-neptune2-2021.cfg)
//   Seite:  X-Anschluss  Step PE3  Dir PE2  Freigabe PE4
//   Höhe:   Z-Anschluss  Step PB5  Dir PB4  Freigabe PB8
//   Rad:    Y-Anschluss  Step PE0  Dir PB9  Freigabe PE1
//   Endschalter rechts: X-Eingang PA15, links: Y-Eingang PA12
static GPIO_TypeDef *const PORTS[] = {GPIOA, GPIOB, GPIOC, GPIOD, GPIOE};
enum Art : uint8_t { ANALOG = 0x0, EIN = 0x4, EIN_PULL = 0x8, AUS = 0x2, AUS_SCHNELL = 0x3, AF = 0xB };

static void pin(char port, uint8_t nr, Art art, bool hoch = false) {
  GPIO_TypeDef *g = PORTS[port - 'A'];
  g->BSRR = hoch ? 1u << nr : 1u << (nr + 16);
  volatile uint32_t &cr = nr < 8 ? g->CRL : g->CRH;
  uint8_t s = (nr & 7) * 4;
  cr = (cr & ~(0xFu << s)) | (uint32_t)art << s;
}

static volatile uint32_t zeit = 0;
uint32_t ms() { return zeit; }
void warte(uint32_t dauer) { uint32_t t = zeit; while (zeit - t <= dauer) __NOP(); }
extern "C" void SysTick_Handler() { zeit = zeit + 1; }

static void warteUs(uint32_t us) { for (volatile uint32_t i = us * 8; i; i = i - 1) {} }

Sperre::Sperre() : alt(__get_PRIMASK()) { __disable_irq(); }
Sperre::~Sperre() { __set_PRIMASK(alt); }

// ---------- Motoren ----------
static volatile bool seiteUm = false, hoeheUm = false;
void umkehren(bool s, bool h) { seiteUm = s; hoeheUm = h; }

static bool rechts() { return GPIOA->IDR & (1u << 15); }
static bool links() { return GPIOA->IDR & (1u << 12); }
void tasterLernen() { Sperre s; tasten.t[0].lerne(rechts()); tasten.t[1].lerne(links()); }

extern "C" void TIM2_IRQHandler() {
  static uint8_t teiler = 0;
  TIM2->SR = 0;
  int8_t s = seite.tick(), h = hoehe.tick(), r = rad.tick();
  if (s) GPIOE->BSRR = ((s > 0) != seiteUm) ? 1u << 2 : 1u << 18;
  // Wie beim Neptune 2 ab Werk hebt der Z-Motor mit Dir = 0
  if (h) GPIOB->BSRR = ((h > 0) != hoeheUm) ? 1u << 20 : 1u << 4;
  if (r) GPIOB->BSRR = r > 0 ? 1u << 9 : 1u << 25;
  if (s || h || r) {
    warteUs(1);
    if (s) GPIOE->BSRR = 1u << 3;
    if (h) GPIOB->BSRR = 1u << 5;
    if (r) GPIOE->BSRR = 1u << 0;
    warteUs(3);
    GPIOE->BSRR = 1u << 19 | 1u << 16;
    GPIOB->BSRR = 1u << 21;
  }
  if (++teiler >= 10) teiler = 0;
  if (teiler == 0) seite.regeln();
  else if (teiler == 5) hoehe.regeln();
  else if (teiler == 7) rad.regeln();
  else if (teiler == 2) tasten.takt(rechts(), links());
}

void radMotor(bool ein) { GPIOE->BSRR = ein ? 1u << 17 : 1u << 1; }
void motorenEin() { GPIOE->BSRR = 1u << 20; GPIOB->BSRR = 1u << 24; }

// ---------- Start ----------
static uint32_t taktStart() {
  RCC->CR |= RCC_CR_HSION;
  while (!(RCC->CR & RCC_CR_HSIRDY)) {}
  RCC->CFGR &= ~RCC_CFGR_SW;
  while (RCC->CFGR & RCC_CFGR_SWS) {}
  RCC->CR &= ~RCC_CR_PLLON;
  while (RCC->CR & RCC_CR_PLLRDY) {}
  FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_1;
  RCC->CR |= RCC_CR_HSEON;
  uint32_t n = 500000;
  while (!(RCC->CR & RCC_CR_HSERDY) && --n) {}
  bool quarz = n != 0;
  // Quarz 8 MHz x 9 = 72 MHz, sonst interner Takt 4 MHz x 16 = 64 MHz
  RCC->CFGR = RCC_CFGR_PPRE1_DIV2 | (quarz ? RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9 : RCC_CFGR_PLLMULL16);
  RCC->CR |= RCC_CR_PLLON;
  while (!(RCC->CR & RCC_CR_PLLRDY)) {}
  RCC->CFGR |= RCC_CFGR_SW_PLL;
  while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {}
  return quarz ? 72000000 : 64000000;
}

void boardStart() {
  __disable_irq();
  // Reste des Bootloaders abschalten
  SysTick->CTRL = 0;
  for (int i = 0; i < 3; i++) { NVIC->ICER[i] = 0xFFFFFFFF; NVIC->ICPR[i] = 0xFFFFFFFF; }
  RCC->APB1RSTR = 0xFFFFFFFF; RCC->APB1RSTR = 0;
  RCC->APB2RSTR = 0xFFFFFFFF; RCC->APB2RSTR = 0;
  uint32_t takt = taktStart();
  RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_IOPCEN |
                  RCC_APB2ENR_IOPDEN | RCC_APB2ENR_IOPEEN;
  RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
  RCC->AHBENR |= RCC_AHBENR_FSMCEN;
  AFIO->MAPR = AFIO_MAPR_SWJ_CFG_JTAGDISABLE;  // PB3, PB4 und PA15 vom JTAG lösen
  AFIO->MAPR2 = AFIO_MAPR2_FSMC_NADV_REMAP;

  // Alle Leistungsausgänge aus: Düse, Heizbett, zweiter Lüfter
  pin('C', 3, AUS); pin('A', 0, AUS); pin('B', 0, AUS);
  pin('B', 1, AUS, true);  // Lüfteranschluss FAN dauernd an, zum Kühlen der Treiber
  // Alle Treiber gesperrt (Freigabe ist bei 0 aktiv)
  pin('E', 4, AUS, true); pin('E', 1, AUS, true); pin('B', 8, AUS, true); pin('B', 3, AUS, true); pin('A', 3, AUS, true);
  pin('E', 0, AUS_SCHNELL); pin('B', 9, AUS_SCHNELL); pin('E', 3, AUS_SCHNELL); pin('E', 2, AUS_SCHNELL); pin('B', 5, AUS_SCHNELL); pin('B', 4, AUS_SCHNELL);
  // Touch, am selben Bus hängt ein Speicherchip (PB12 bleibt hoch)
  pin('B', 12, AUS, true); pin('A', 7, AUS, true);
  pin('B', 13, AUS); pin('B', 15, AUS); pin('B', 14, EIN);
  pin('A', 15, EIN_PULL, true); pin('A', 12, EIN_PULL, true);  // Endschalter gegen Masse

  SysTick->LOAD = takt / 1000 - 1;
  SysTick->VAL = 0;
  SysTick->CTRL = 7;
  TIM2->PSC = 0;
  TIM2->ARR = takt / TAKT_HZ - 1;
  TIM2->EGR = TIM_EGR_UG;
  TIM2->SR = 0;
  TIM2->DIER = TIM_DIER_UIE;
  TIM2->CR1 = TIM_CR1_CEN;
  NVIC_SetPriority(TIM2_IRQn, 0);
  NVIC_SetPriority(SysTick_IRQn, 1);
  NVIC_EnableIRQ(TIM2_IRQn);
  __enable_irq();
}

// ---------- Touch (XPT2046) ----------
static uint8_t spi(uint8_t aus) {
  uint8_t ein = 0;
  for (uint8_t b = 0x80; b; b >>= 1) {
    GPIOB->BSRR = (aus & b) ? 1u << 15 : 1u << 31;
    warteUs(1);
    if (GPIOB->IDR & (1u << 14)) ein |= b;
    GPIOB->BSRR = 1u << 13;
    warteUs(1);
    GPIOB->BSRR = 1u << 29;
  }
  return ein;
}
static int32_t kanal(uint8_t befehl) {  // Mittelwert der drei Messungen
  int32_t w[3];
  for (int32_t &x : w) {
    spi(befehl);
    uint8_t h = spi(0);
    x = (h << 4 | spi(0) >> 4) & 0xFFF;
  }
  int32_t lo = w[0] < w[1] ? w[0] : w[1], hi = w[0] < w[1] ? w[1] : w[0];
  return w[2] < lo ? lo : w[2] > hi ? hi : w[2];
}
bool touchRoh(int32_t &x, int32_t &y) {
  const int32_t DRUCK = 50;
  GPIOA->BSRR = 1u << 23;
  bool da = kanal(0xB0) >= DRUCK;
  if (da) {
    x = kanal(0x90);
    y = kanal(0xD0);
    da = kanal(0xB0) >= DRUCK;
  }
  GPIOA->BSRR = 1u << 7;
  return da;
}

// ---------- Flash ----------
static const uint32_t SEITE_FLASH = 0x0807F800;  // letzte 2-KB-Seite von 512 KB
const void *flashLesen() { return (const void *)SEITE_FLASH; }
void flashSchreiben(const void *daten, uint16_t bytes) {
  FLASH->KEYR = 0x45670123; FLASH->KEYR = 0xCDEF89AB;
  FLASH->SR = FLASH_SR_EOP | FLASH_SR_PGERR | FLASH_SR_WRPRTERR;
  FLASH->CR = FLASH_CR_PER;
  FLASH->AR = SEITE_FLASH;
  FLASH->CR = FLASH_CR_PER | FLASH_CR_STRT;
  while (FLASH->SR & FLASH_SR_BSY) {}
  FLASH->CR = FLASH_CR_PG;
  const uint16_t *q = (const uint16_t *)daten;
  volatile uint16_t *z = (volatile uint16_t *)SEITE_FLASH;
  for (uint16_t i = 0; i < (bytes + 1) / 2; i++) {
    z[i] = q[i];
    while (FLASH->SR & FLASH_SR_BSY) {}
  }
  FLASH->CR = FLASH_CR_LOCK;
}

// ---------- Display am FSMC ----------
#define LCD_REG (*(volatile uint16_t *)0x6001FFFE)
#define LCD_RAM (*(volatile uint16_t *)0x60020000)
uint16_t lcdKennung = 0;

// Registerwerte wie in der Werksfirmware V1.0.4 des Boards.
// Aufbau: Befehl, Anzahl, Werte
static const uint8_t START_9488[] = {
  0xF7, 4, 0xA9, 0x51, 0x2C, 0x82,
  0xEC, 4, 0x00, 0x02, 0x03, 0x7A,
  0xC0, 2, 0x13, 0x13,
  0xC1, 1, 0x41,
  0xC5, 3, 0x00, 0x28, 0x80,
  0xB1, 2, 0xB0, 0x11,
  0xB4, 1, 0x02,
  0xB6, 2, 0x02, 0x22,
  0xB7, 1, 0xC6,
  0xBE, 2, 0x00, 0x04,
  0xE9, 1, 0x00,
  0xF4, 3, 0x00, 0x00, 0x0F,
  0xE0, 15, 0x00, 0x04, 0x0E, 0x08, 0x17, 0x0A, 0x40, 0x79, 0x4D, 0x07, 0x0E, 0x0A, 0x1A, 0x1D, 0x0F,
  0xE1, 15, 0x00, 0x1B, 0x1F, 0x02, 0x10, 0x05, 0x32, 0x34, 0x43, 0x02, 0x0A, 0x09, 0x33, 0x37, 0x0F,
};
static const uint8_t START_9486[] = {
  0xC0, 2, 0x0B, 0x0B,
  0xC1, 1, 0x43,
  0xC5, 2, 0x00, 0x40,
  0xB1, 2, 0xB0, 0x11,
  0xC2, 1, 0x22,
  0xB4, 1, 0x02,
  0xB7, 1, 0xC6,
  0xE0, 15, 0x0F, 0x19, 0x17, 0x06, 0x0B, 0x05, 0x49, 0x67, 0x3D, 0x07, 0x12, 0x05, 0x17, 0x0A, 0x00,
  0xE1, 15, 0x0F, 0x38, 0x3A, 0x08, 0x09, 0x02, 0x4D, 0x52, 0x38, 0x06, 0x0D, 0x01, 0x24, 0x20, 0x00,
  0xF2, 9, 0x18, 0xA3, 0x12, 0x02, 0xB2, 0x12, 0xFF, 0x10, 0x00,
  0xF8, 2, 0x21, 0x04,
  0xF9, 2, 0x00, 0x08,
  0xF1, 6, 0x36, 0x04, 0x00, 0x3C, 0x0F, 0x8F,
};

static void befehl(uint8_t b) { LCD_REG = b; __DSB(); }
static void wert(uint8_t w) { LCD_RAM = w; __DSB(); }

void lcdStart(bool drehen, bool spiegeln) {
  static const uint8_t PORT_D[] = {0, 1, 4, 5, 7, 8, 9, 10, 11, 14, 15};
  for (uint8_t n : PORT_D) pin('D', n, AF);
  for (uint8_t n = 7; n <= 15; n++) pin('E', n, AF);
  FSMC_Bank1->BTCR[0] = FSMC_BCRx_WREN | FSMC_BCRx_MWID_0 | FSMC_BCRx_MBKEN;
  FSMC_Bank1->BTCR[1] = 15u << 8 | 15u;
  pin('D', 13, AUS);  // Licht aus, solange das Bild ungültig ist
  pin('C', 6, AUS, true);
  warte(10); GPIOC->BSRR = 1u << 22;
  warte(20); GPIOC->BSRR = 1u << 6;
  warte(150);

  befehl(0xD3);
  (void)LCD_RAM; (void)LCD_RAM;
  uint16_t h = LCD_RAM & 0xFF;
  lcdKennung = h << 8 | (LCD_RAM & 0xFF);

  bool ist86 = lcdKennung == 0x9486;
  const uint8_t *p = ist86 ? START_9486 : START_9488;
  const uint8_t *ende = p + (ist86 ? sizeof START_9486 : sizeof START_9488);
  // Unbekannter Baustein: nur die Befehle, die alle verstehen
  if (ist86 || lcdKennung == 0x9488)
    while (p < ende) {
      befehl(*p++);
      for (uint8_t n = *p++; n; n--) wert(*p++);
    }
  uint8_t lage = lcdKennung == 0x9488 ? 0xA8 : 0xE8;
  if (drehen) lage ^= 0xC0;
  if (spiegeln) lage ^= 0x80;
  befehl(0x36); wert(lage);
  befehl(0x3A); wert(0x55);  // 16 Bit je Punkt
  befehl(0x11); warte(120);
  befehl(0x29); warte(50);
  static uint16_t leer[480];
  lcdFenster(0, 0, 480, 320);
  for (int i = 0; i < 320; i++) lcdPunkte(leer, 480);
  GPIOD->BSRR = 1u << 13;
}

void lcdFenster(uint16_t x, uint16_t y, uint16_t b, uint16_t h) {
  uint16_t x2 = x + b - 1, y2 = y + h - 1;
  befehl(0x2A); wert(x >> 8); wert(x & 255); wert(x2 >> 8); wert(x2 & 255);
  befehl(0x2B); wert(y >> 8); wert(y & 255); wert(y2 >> 8); wert(y2 & 255);
  befehl(0x2C);
}
void lcdPunkte(const uint16_t *p, uint32_t n) { while (n--) LCD_RAM = *p++; }

// ---------- Startcode ----------
extern "C" {
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
extern void (*__init_array_start[])(); extern void (*__init_array_end[])();
int main();
void Reset_Handler() {
  __disable_irq();
  SCB->VTOR = 0x08007000;  // der Bootloader belegt die ersten 28 KB
  for (uint32_t *q = &_sidata, *z = &_sdata; z < &_edata;) *z++ = *q++;
  for (uint32_t *z = &_sbss; z < &_ebss;) *z++ = 0;
  for (auto f = __init_array_start; f < __init_array_end; f++) (*f)();
  main();
  for (;;) {}
}
// Bei einem Absturz Motoren stromlos schalten statt weiterfahren
void Fehler_Handler() {
  __disable_irq();
  GPIOE->BSRR = 1u << 4 | 1u << 1; GPIOB->BSRR = 1u << 8;
  for (;;) {}
}
typedef void (*Vektor)();
__attribute__((section(".vektoren"), used)) const Vektor VEKTOREN[16 + 60] = {
  (Vektor)&_estack, Reset_Handler, Fehler_Handler, Fehler_Handler, Fehler_Handler, Fehler_Handler, Fehler_Handler,
  0, 0, 0, 0, Fehler_Handler, Fehler_Handler, 0, Fehler_Handler, SysTick_Handler,
#define V4 Fehler_Handler, Fehler_Handler, Fehler_Handler, Fehler_Handler
  V4, V4, V4, V4, V4, V4, V4, TIM2_IRQHandler, Fehler_Handler, Fehler_Handler, Fehler_Handler, V4, V4, V4, V4, V4, V4, V4,
};
}
