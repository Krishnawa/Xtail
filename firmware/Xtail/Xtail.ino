/*
  WS2812 vehicle lighting: startup show, tail light, smooth sequential indicators,
  brake strobe
  Target: ATtiny85 (ATtinyCore or damellis attiny core), 8 MHz internal clock
  Library: Adafruit_NeoPixel

  Pin mapping (Xtail Rev A, U3 is the 20-pin package -> ATtiny85 port -> Arduino pin):
    Left input   U3 pin 12  PB1  1   active low, pull-up
    Right input  U3 pin 14  PB2  2   active low, pull-up
    Brake input  U3 pin 2   PB3  3   active low, pull-up
    WS2812 data  U3 pin 5   PB4  4

  Priority: indicator (sweeping or pulses still arriving) > brake > tail light.
  Braking during a turn: the turn side keeps sweeping, the rest is solid brake red.
  Hazards (left + right together): the sweep runs from the centre to both ends.
  The startup show runs once at power-up and stops at once if any input turns on.
*/

#include <Adafruit_NeoPixel.h>
#include <avr/pgmspace.h>
#include <avr/power.h>

// The LED signal timing depends on the real clock matching this setting.
// A mismatch makes the strip stay full white.
#if F_CPU != 8000000L
#error "Select the 8 MHz (internal) clock in the Tools menu"
#endif

// ---------------------------------------------------------------- pins
#define BIT_LEFT    PB1
#define BIT_RIGHT   PB2
#define BIT_BRAKE   PB3
#define PIN_LED     4              // PB4 (Arduino numbering)

#define IN_LOW(b)   (!(PINB & _BV(b)))   // active-low read, direct port access

// ---------------------------------------------------------------- strip
#define NUM_LEDS       35
#define INDEX0_IS_LEFT 1           // set to 0 if LED index 0 is the RIGHT end
#define TURN_LEDS      12          // LEDs at each end kept for the indicator while braking

// Fixed colour constants (no setBrightness(), which is destructive)
static const uint32_t C_TAIL      = 0x7F0000UL;   // red, 50 %
static const uint32_t C_BRAKE     = 0xFF0000UL;   // red, 100 %
static const uint32_t C_BRAKE_OFF = 0x000000UL;   // brake OFF phase: dark (use C_TAIL for a
                                                  // dim red that never goes fully dark)

// Tail red (127,0,0) and indicator amber (255,160,0) as separate channels.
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

// How many times the pattern plays before the brake light stays solid.
// 0 = keep strobing for as long as the brake is held.
#define BRAKE_REPEATS  2

// ---------------------------------------------------------------- sweep timing (ms)
// The whole sweep must end before the next flasher pulse (500 ms at 120 flashes/min),
// or that pulse is skipped. If NUM_LEDS changes, change STEP_MS to keep it under that.
#define STEP_MS        5           // time for the front to advance one LED
#define SOFT_W         8           // width of the soft leading edge, in LEDs
#define FILL_MS        ((NUM_LEDS + SOFT_W) * STEP_MS)   // 215 ms
#define HOLD_MS        50          // all LEDs fully lit
#define FADE_MS        160         // fade back to tail light
#define SWEEP_TOTAL_MS (FILL_MS + HOLD_MS + FADE_MS)     // 425 ms
#define FRAME_MS       4           // redraw interval during a sweep or fade

#define RELEASE_MS     160         // brake released: fade to tail light

// ---------------------------------------------------------------- startup show (ms)
// Comets run from both ends to the centre, a rainbow bursts outwards and flows,
// then tail red spreads from the centre to the ends.
#define STARTUP_SHOW   1           // 0 = go straight to the tail light
#define SHOW_COMET_MS  600         // comets reach the centre
#define SHOW_BURST_MS  600         // rainbow opens to the ends
#define SHOW_FLOW_MS   700         // full rainbow keeps flowing
#define SHOW_RED_MS    700         // tail red spreads over the rainbow
#define SHOW_TOTAL_MS  (SHOW_COMET_MS + SHOW_BURST_MS + SHOW_FLOW_MS + SHOW_RED_MS)
#define SHOW_FRAME_MS  5

#define HAZARD_SYNC_MS   30        // left + right within this time = hazards
#define IND_TIMEOUT_MS   650       // > max OFF time (~500 ms) + margin
#define STEADY_REPEAT_MS 800       // repeat rate if an input is held low steadily

Adafruit_NeoPixel strip(NUM_LEDS, PIN_LED, NEO_GRB + NEO_KHZ800);

// ---------------------------------------------------------------- state
enum : uint8_t { S_NONE, S_TAIL, S_BRAKE, S_SWEEP, S_RELEASE, S_TURN_BRAKE };
static uint8_t  shown = S_NONE;    // what is currently on the strip

// indicator pulse detection
static bool     prevL, prevR;
static bool     aliveL, aliveR;    // pulses seen within IND_TIMEOUT_MS
static uint32_t lastL, lastR;

// sweep animation
static bool     sweeping;
#define DIR_LEFT  1                // right -> left
#define DIR_RIGHT 2                // left -> right
#define DIR_BOTH  3                // hazards: centre -> both ends
static uint8_t  sweepDir;
static uint32_t sweepStart;
static uint32_t lastFrame;

// brake pattern
static bool     brakeActive;
static uint8_t  brakeIdx;
static uint8_t  brakeLoops;        // patterns played since the brake was pressed
static uint32_t brakeT;

// brake release fade
static uint8_t  releaseFrom;       // red level when the brake was released
static uint32_t releaseStart;

#if STARTUP_SHOW
static bool     showing = true;
#endif

// ---------------------------------------------------------------- helpers
// Cheap gamma (square law) so brightness ramps look even to the eye
static inline uint8_t gam(uint8_t v) { return ((uint16_t)v * v + v) >> 8; }

// S-curve 0..255 -> 0..255, so ramps start and stop gently
static uint8_t ease(uint8_t v) {
  if (v == 255) return 255;
  return ((uint32_t)gam(v) * (765 - 2 * (uint16_t)v)) >> 8;
}

// a -> b as v goes 0..255
static uint8_t blend(uint8_t a, uint8_t b, uint8_t v) {
  const uint16_t w = v + (v >> 7);                // 0..256, so 255 gives exactly b
  return ((uint16_t)a * (256 - w) + (uint16_t)b * w) >> 8;
}

// Position x along a ramp of the given length -> 0..255 (len up to 256)
static uint8_t ramp(int16_t x, uint16_t len) {
  if (x <= 0) return 0;
  if ((uint16_t)x >= len) return 255;
  return ((uint16_t)x * 255) / len;
}

static uint32_t tailToAmber(uint8_t v) {
  return Adafruit_NeoPixel::Color(blend(TAIL_R, AMBER_R, v), blend(0, AMBER_G, v), 0);
}

// Position of LED i counted from the left end
static inline uint8_t fromLeft(uint8_t i) {
#if INDEX0_IS_LEFT
  return i;
#else
  return NUM_LEDS - 1 - i;
#endif
}

// True if position p belongs to the indicator while braking
static bool inTurnZone(uint8_t p) {
  return ((sweepDir & DIR_LEFT)  && p < TURN_LEDS) ||
         ((sweepDir & DIR_RIGHT) && p >= NUM_LEDS - TURN_LEDS);
}

static void drawSweep(uint16_t el, bool brake) {
  const bool fading = el >= FILL_MS + HOLD_MS;
  uint8_t fade = 0;
  if (fading) fade = gam(ease(255 - ramp(el - (FILL_MS + HOLD_MS), FADE_MS)));

  // Soft-edged front, position in 1/16 LED units
  const int16_t front = (int16_t)((el * 16) / STEP_MS);

  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    const uint8_t p = fromLeft(i);
    if (brake && !inTurnZone(p)) {
      strip.setPixelColor(i, C_BRAKE);
      continue;
    }
    uint8_t v = fade;
    if (!fading) {
      uint8_t d;                                  // distance from where the sweep starts
      if (sweepDir == DIR_LEFT)       d = NUM_LEDS - 1 - p;
      else if (sweepDir == DIR_RIGHT) d = p;
      else d = (2 * p >= NUM_LEDS - 1) ? 2 * p - (NUM_LEDS - 1) : (NUM_LEDS - 1) - 2 * p;
      v = gam(ease(ramp(front - (int16_t)d * 16, SOFT_W * 16)));
    }
    strip.setPixelColor(i, tailToAmber(v));
  }
  strip.show();
}

// Braking between two indicator sweeps: turn side at tail level, the rest solid brake
static void showTurnBrake() {
  if (shown == S_TURN_BRAKE) return;
  for (uint8_t i = 0; i < NUM_LEDS; i++)
    strip.setPixelColor(i, inTurnZone(fromLeft(i)) ? C_TAIL : C_BRAKE);
  strip.show();
  shown = S_TURN_BRAKE;
}

#if STARTUP_SHOW
// Colour wheel. r + g + b is always 255, so a full rainbow draws no more current
// than one colour at full brightness.
static void wheel(uint8_t h, uint8_t &r, uint8_t &g, uint8_t &b) {
  if (h < 85)       {           r = 255 - h * 3; g = h * 3;       b = 0; }
  else if (h < 170) { h -= 85;  r = 0;           g = 255 - h * 3; b = h * 3; }
  else              { h -= 170; r = h * 3;       g = 0;           b = 255 - h * 3; }
}

// Front that covers the half strip (plus its own soft edge) in dur ms
#define HALF16   ((NUM_LEDS - 1) * 8)             // centre to end, in 1/16 LED
#define EDGE16   96                               // soft edge, 6 LEDs
#define COMET16  160                              // comet tail, 10 LEDs
static int16_t showFront(uint16_t t, uint16_t dur, uint16_t extra) {
  if (t >= dur) return HALF16 + extra;
  return ((uint32_t)t * (HALF16 + extra)) / dur;
}

static void drawShow(uint16_t el) {
  const uint8_t hueShift = el / 5;
  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    int8_t  c   = (int8_t)(2 * i - (NUM_LEDS - 1));
    int16_t d16 = (int16_t)(c < 0 ? -c : c) * 8;  // distance from the centre
    uint8_t r, g, b, v;

    if (el < SHOW_COMET_MS) {
      // head runs from the end to the centre, tail fades out behind it
      int16_t behind = showFront(el, SHOW_COMET_MS, COMET16) - (HALF16 - d16);
      v = (behind < 0) ? 0 : 255 - ramp(behind, COMET16);
      wheel(135 + ramp(behind, COMET16) / 4, r, g, b);   // cyan head, violet tail
    } else {
      const uint16_t t = el - SHOW_COMET_MS;
      v = ease(ramp(showFront(t, SHOW_BURST_MS, EDGE16) - d16, EDGE16));
      wheel((uint8_t)(d16 / 2) - hueShift, r, g, b);
    }
    v = gam(v);
    r = blend(0, r, v);
    g = blend(0, g, v);
    b = blend(0, b, v);

    if (el >= SHOW_COMET_MS + SHOW_BURST_MS + SHOW_FLOW_MS) {
      const uint16_t t = el - (SHOW_COMET_MS + SHOW_BURST_MS + SHOW_FLOW_MS);
      v = ease(ramp(showFront(t, SHOW_RED_MS, EDGE16) - d16, EDGE16));
      r = blend(r, TAIL_R, v);
      g = blend(g, 0, v);
      b = blend(b, 0, v);
    }
    strip.setPixelColor(i, r, g, b);
  }
  strip.show();
}
#endif

// Tail light. After braking it fades in from the last brake level.
static void showTail(uint32_t now) {
  if (shown == S_TAIL) return;

  if (shown == S_BRAKE) {
    shown        = S_RELEASE;
    releaseStart = now;
    lastFrame    = now;
    return;
  }
  if (shown == S_RELEASE && (now - releaseStart) < RELEASE_MS) {
    if ((now - lastFrame) >= FRAME_MS) {
      lastFrame = now;
      const uint8_t k = ease(ramp(now - releaseStart, RELEASE_MS));
      strip.fill(Adafruit_NeoPixel::Color(blend(releaseFrom, TAIL_R, k), 0, 0));
      strip.show();
    }
    return;
  }
  strip.fill(C_TAIL);
  strip.show();
  shown = S_TAIL;
}

static void drawBrake(bool on) {
  const uint32_t c = on ? C_BRAKE : C_BRAKE_OFF;
  strip.fill(c);
  strip.show();
  releaseFrom = c >> 16;
  shown = S_BRAKE;
}

// ---------------------------------------------------------------- setup
void setup() {
  // A new ATtiny85 divides its 8 MHz clock by 8 (CKDIV8 fuse). Undo that here, so the
  // timing is right even if Burn Bootloader was never run.
  clock_prescale_set(clock_div_1);

  DDRB  &= ~(_BV(BIT_LEFT) | _BV(BIT_RIGHT) | _BV(BIT_BRAKE));  // inputs
  PORTB |=  (_BV(BIT_LEFT) | _BV(BIT_RIGHT) | _BV(BIT_BRAKE));  // pull-ups
  strip.begin();
  strip.show();                                   // all off until the first frame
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

#if STARTUP_SHOW
  // ---- startup show, dropped as soon as a real signal arrives
  if (showing) {
    if (now >= SHOW_TOTAL_MS || lowL || lowR || brake) {
      showing = false;                            // fall through to normal operation
    } else {
      if ((now - lastFrame) >= SHOW_FRAME_MS) {
        lastFrame = now;
        drawShow(now);
      }
      return;
    }
  }
#endif

  // ---- start a sweep on a new pulse (ignored while one is running, so a
  //      sweep always runs to completion even if the input goes inactive)
  if (!sweeping) {
    const bool steady = (now - sweepStart) >= STEADY_REPEAT_MS;
    if (edgeL || edgeR || ((lowL || lowR) && steady)) {
      sweeping    = true;
      sweepDir    = (lowL ? DIR_LEFT : 0) | (lowR ? DIR_RIGHT : 0);
      sweepStart  = now;
      lastFrame   = now - FRAME_MS;              // draw first frame immediately
      brakeActive = false;
    }
  }

  // ---- priority 1: indicator sweep
  if (sweeping) {
    const uint16_t el = (uint16_t)(now - sweepStart);
    // the two hazard inputs can arrive a few ms apart
    if (el < HAZARD_SYNC_MS && lowL && lowR) sweepDir = DIR_BOTH;
    if (el >= SWEEP_TOTAL_MS) {
      sweeping = false;                          // fall through to idle logic
    } else {
      if ((now - lastFrame) >= FRAME_MS) {
        lastFrame = now;
        drawSweep(el, brake);
        shown = S_SWEEP;
      }
      return;
    }
  }

  // ---- priority 2: brake. While an indicator is active the turn side stays with it
  if (brake && (aliveL || aliveR)) {
    brakeActive = false;
    showTurnBrake();
    return;
  }
  if (brake) {
    if (!brakeActive) {
      brakeActive = true;
      brakeIdx    = 0;
      brakeLoops  = 0;
      brakeT      = now;
      drawBrake(true);
    } else if (!BRAKE_REPEATS || brakeLoops != BRAKE_REPEATS) {
      const uint8_t dur = pgm_read_byte(&BRAKE_SEQ[brakeIdx]);
      if ((now - brakeT) >= dur) {
        brakeT += dur;                           // no drift
        if (++brakeIdx >= BRAKE_SEQ_LEN) {
          brakeIdx = 0;
          if (BRAKE_REPEATS) brakeLoops++;        // last one leaves the strip ON
        }
        drawBrake(!(brakeIdx & 1));              // even index = ON
      }
    }
    return;
  }

  // ---- priority 3: tail light
  brakeActive = false;
  showTail(now);
}
