/*
  WS2812 vehicle lighting: tail light, smooth sequential indicators, brake strobe
  Target: ATtiny85 (ATtinyCore or damellis attiny core), 8 MHz internal clock
  Library: Adafruit_NeoPixel

  Pin mapping (Xtail Rev A, U3 is the 20-pin package -> ATtiny85 port -> Arduino pin):
    Left input   U3 pin 12  PB1  1   active low, pull-up
    Right input  U3 pin 14  PB2  2   active low, pull-up
    Brake input  U3 pin 2   PB3  3   active low, pull-up
    WS2812 data  U3 pin 5   PB4  4

  Priority: indicator (sweeping or pulses still arriving) > brake > tail light.
*/

#include <Adafruit_NeoPixel.h>
#include <avr/pgmspace.h>

// ---------------------------------------------------------------- pins
#define BIT_LEFT    PB1
#define BIT_RIGHT   PB2
#define BIT_BRAKE   PB3
#define PIN_LED     4              // PB4 (Arduino numbering)

#define IN_LOW(b)   (!(PINB & _BV(b)))   // active-low read, direct port access

// ---------------------------------------------------------------- strip
#define NUM_LEDS       35
#define INDEX0_IS_LEFT 1           // set to 0 if LED index 0 is the RIGHT end

// Fixed colour constants (no setBrightness(), which is destructive)
static const uint32_t C_TAIL      = 0x7F0000UL;   // red, 50 %
static const uint32_t C_BRAKE     = 0xFF0000UL;   // red, 100 %
static const uint32_t C_BRAKE_OFF = 0x000000UL;   // brake OFF phase: dark (use C_TAIL for a
                                                  // dim red that never goes fully dark)

// Amber for the indicator. Tail red (127,0,0) -> amber (255,160,0).
#define TAIL_R   127
#define AMBER_R  255
#define AMBER_G  160

// ---------------------------------------------------------------- brake pattern
// Sequence of alternating ON/OFF durations in ms (even index = ON, odd = OFF).
// It loops for as long as the brake input is active.
//   0 = original F1 style: 20 ms ON / 60 ms OFF
//   1 = four strobes then a short solid hold (recommended, rhythm is easy to notice)
//   2 = triple pulse then a pause
#define BRAKE_PATTERN 2

#if BRAKE_PATTERN == 0
static const uint8_t BRAKE_SEQ[] PROGMEM = { 20, 60 };
#elif BRAKE_PATTERN == 1
static const uint8_t BRAKE_SEQ[] PROGMEM = { 20, 60, 20, 60, 20, 60, 20, 60, 160, 60 };
#else
static const uint8_t BRAKE_SEQ[] PROGMEM = { 20, 50, 20, 50, 20, 200 };
#endif
#define BRAKE_SEQ_LEN  ((uint8_t)sizeof(BRAKE_SEQ))

// ---------------------------------------------------------------- sweep timing (ms)
// The whole sweep must end before the next flasher pulse (500 ms at 120 flashes/min),
// or that pulse is skipped. If NUM_LEDS changes, change STEP_MS to keep it under that.
#define STEP_MS        6           // time for the front to advance one LED
#define SOFT_W         3           // width of the soft leading edge, in LEDs
#define FILL_MS        ((NUM_LEDS + SOFT_W) * STEP_MS)   // 228 ms
#define HOLD_MS        50          // all LEDs fully lit
#define FADE_MS        100         // fade back to tail light
#define SWEEP_TOTAL_MS (FILL_MS + HOLD_MS + FADE_MS)     // 378 ms
#define FRAME_MS       4           // redraw interval during the sweep

#define IND_TIMEOUT_MS   650       // > max OFF time (~500 ms) + margin
#define STEADY_REPEAT_MS 800       // repeat rate if an input is held low steadily

Adafruit_NeoPixel strip(NUM_LEDS, PIN_LED, NEO_GRB + NEO_KHZ800);

// ---------------------------------------------------------------- state
enum : uint8_t { S_NONE, S_TAIL, S_BRAKE, S_SWEEP };
static uint8_t  shown = S_NONE;    // what is currently on the strip

// indicator pulse detection
static bool     prevL, prevR;
static bool     aliveL, aliveR;    // pulses seen within IND_TIMEOUT_MS
static uint32_t lastL, lastR;

// sweep animation
static bool     sweeping;
static uint8_t  sweepDir;          // 1 = left (right->left), 2 = right (left->right)
static uint32_t sweepStart;
static uint32_t lastFrame;

// brake pattern
static bool     brakeActive;
static uint8_t  brakeIdx;
static uint32_t brakeT;

// ---------------------------------------------------------------- helpers
// Cheap gamma (square law) so brightness ramps look even to the eye
static inline uint8_t gam(uint8_t v) { return ((uint16_t)v * v) >> 8; }

// Mix tail red -> amber, v = 0..255 (already gamma corrected)
static uint32_t mix(uint8_t v) {
  uint8_t r = TAIL_R + (uint8_t)(((AMBER_R - TAIL_R + 1) * (uint16_t)v) >> 8);
  uint8_t g = (uint8_t)(((AMBER_G + 1) * (uint16_t)v) >> 8);
  return ((uint32_t)r << 16) | ((uint32_t)g << 8);
}

static void drawSweep(uint16_t el, bool leftDir) {
  // Fade-out phase: whole strip returns from amber to tail red
  if (el >= FILL_MS + HOLD_MS) {
    uint16_t t = el - (FILL_MS + HOLD_MS);
    uint16_t k = (t * 255) / FADE_MS;
    if (k > 255) k = 255;
    strip.fill(mix(gam(255 - k)));
    strip.show();
    return;
  }

  // Fill phase: soft-edged front, position in 1/16 LED units
  int16_t front = (int16_t)(((uint16_t)el * 16) / STEP_MS);

  for (uint8_t i = 0; i < NUM_LEDS; i++) {
#if INDEX0_IS_LEFT
    uint8_t p = i;                                // 0 = leftmost
#else
    uint8_t p = NUM_LEDS - 1 - i;
#endif
    uint8_t d = leftDir ? (NUM_LEDS - 1 - p) : p; // distance from the start side
    int16_t diff = front - (int16_t)d * 16;
    uint8_t v = 0;
    if (diff > 0) {
      int16_t x = (diff * 21) >> 2;               // ramp over SOFT_W LEDs (48 units)
      v = (x > 255) ? 255 : (uint8_t)x;
    }
    strip.setPixelColor(i, mix(gam(v)));
  }
  strip.show();
}

static void showTail() {
  if (shown != S_TAIL) {
    strip.fill(C_TAIL);
    strip.show();
    shown = S_TAIL;
  }
}

static void drawBrake(bool on) {
  strip.fill(on ? C_BRAKE : C_BRAKE_OFF);
  strip.show();
  shown = S_BRAKE;
}

// ---------------------------------------------------------------- setup
void setup() {
  DDRB  &= ~(_BV(BIT_LEFT) | _BV(BIT_RIGHT) | _BV(BIT_BRAKE));  // inputs
  PORTB |=  (_BV(BIT_LEFT) | _BV(BIT_RIGHT) | _BV(BIT_BRAKE));  // pull-ups
  strip.begin();
  showTail();
}

// ---------------------------------------------------------------- loop
void loop() {
  const uint32_t now = millis();
  const bool lowL  = IN_LOW(BIT_LEFT);
  const bool lowR  = IN_LOW(BIT_RIGHT);
  const bool brake = IN_LOW(BIT_BRAKE);

  // ---- indicator pulse detection with timeout
  if (lowL) { lastL = now; aliveL = true; }
  else if (aliveL && (now - lastL) >= IND_TIMEOUT_MS) aliveL = false;

  if (lowR) { lastR = now; aliveR = true; }
  else if (aliveR && (now - lastR) >= IND_TIMEOUT_MS) aliveR = false;

  const bool edgeL = lowL && !prevL;
  const bool edgeR = lowR && !prevR;
  prevL = lowL;
  prevR = lowR;

  // ---- start a sweep on a new pulse (ignored while one is running, so a
  //      sweep always runs to completion even if the input goes inactive)
  if (!sweeping) {
    const bool steady = (now - sweepStart) >= STEADY_REPEAT_MS;
    uint8_t d = 0;
    if (edgeL || (lowL && steady))      d = 1;   // left wins if both active
    else if (edgeR || (lowR && steady)) d = 2;
    if (d) {
      sweeping    = true;
      sweepDir    = d;
      sweepStart  = now;
      lastFrame   = now - FRAME_MS;              // draw first frame immediately
      brakeActive = false;
    }
  }

  // ---- priority 1: indicator sweep
  if (sweeping) {
    const uint16_t el = (uint16_t)(now - sweepStart);
    if (el >= SWEEP_TOTAL_MS) {
      sweeping = false;                          // fall through to idle logic
    } else {
      if ((now - lastFrame) >= FRAME_MS) {
        lastFrame = now;
        drawSweep(el, sweepDir == 1);
        shown = S_SWEEP;
      }
      return;
    }
  }

  // ---- priority 2: brake pattern (only when no indicator is active; between
  //      sweeps the indicator keeps control and the strip shows the tail light)
  if (brake && !aliveL && !aliveR) {
    if (!brakeActive) {
      brakeActive = true;
      brakeIdx    = 0;
      brakeT      = now;
      drawBrake(true);
    } else {
      const uint8_t dur = pgm_read_byte(&BRAKE_SEQ[brakeIdx]);
      if ((now - brakeT) >= dur) {
        brakeT += dur;                           // no drift
        if (++brakeIdx >= BRAKE_SEQ_LEN) brakeIdx = 0;
        drawBrake(!(brakeIdx & 1));              // even index = ON
      }
    }
    return;
  }

  // ---- priority 3: tail light
  brakeActive = false;
  showTail();
}
