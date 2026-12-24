/*
  WS2812 vehicle lighting: startup show, tail light, floating indicators,
  brake light with a short dip
  Target: ATtiny85 (ATtinyCore or damellis attiny core), 8 MHz internal clock
  Library: Adafruit_NeoPixel

  Pin mapping (Xtail Rev A, U3 is the 20-pin package -> ATtiny85 port -> Arduino pin):
    Left input   U3 pin 12  PB1  1   active low, pull-up
    Right input  U3 pin 14  PB2  2   active low, pull-up
    Brake input  U3 pin 2   PB3  3   active low, pull-up
    WS2812 data  U3 pin 5   PB4  4

  The tail light shimmers faintly at both ends. The turn side dims while indicating and
  flows back afterwards. The brake bursts out from the centre and ripples away on release.

  Priority: indicator (comet moving or pulses still arriving) > brake > tail light.
  Braking during a turn: the turn side keeps indicating, the rest is the brake light.
  Indicator: a comet runs from the centre to the turn side, the other half stays tail light.
  Hazards (left + right together): comets run from the centre to both ends.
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
#define TAIL_R   32                               // tail light red, 25 % (0..255)
static const uint32_t C_TAIL      = (uint32_t)TAIL_R << 16;
static const uint32_t C_BRAKE     = 0xFF0000UL;   // red, 100 %
static const uint32_t C_BRAKE_OFF = C_TAIL;        // brake OFF phase: drops to tail level, never dark

#define AMBER_R  255
#define AMBER_G  160

// ---------------------------------------------------------------- brake pattern
// Sequence of alternating ON/OFF durations in ms (even index = ON, odd = OFF).
// It loops while the brake is held, until BRAKE_SOLID_MS.
//   0 = solid with a short dip about every half second
//   1 = F1 style: short even pulses, 10 per second
//   2 = triple pulse then a pause
#define BRAKE_PATTERN 0

#if BRAKE_PATTERN == 0
static const uint16_t BRAKE_SEQ[] PROGMEM = { 500, 120 };
#elif BRAKE_PATTERN == 1
static const uint16_t BRAKE_SEQ[] PROGMEM = { 40, 60 };
#else
static const uint16_t BRAKE_SEQ[] PROGMEM = { 20, 50, 20, 50, 20, 200 };
#endif
#define BRAKE_SEQ_LEN  ((uint8_t)(sizeof(BRAKE_SEQ) / sizeof(BRAKE_SEQ[0])))

#define BRAKE_SOLID_MS    3000     // held this long: finish the pattern, then stay solid
                                   // (0 = keep repeating the pattern)

// Two quick presses give a burst of fast flashes, which finishes even if the brake is released
#define DOUBLE_TAP_MS     2000      // longest time between the two presses (0 = off)
#define ALERT_FLASHES     8
#define ALERT_HALF_MS     50       // ON time, and also OFF time, of each flash
#define ALERT_MS          (ALERT_FLASHES * 2 * ALERT_HALF_MS)    // 800 ms
#define BRAKE_DEBOUNCE_MS 25       // shorter gaps are switch bounce, not a release

// ---------------------------------------------------------------- indicator comet
// Each flasher pulse sends one amber comet from the centre to the end on the turn side.
// Its travel time follows the measured flasher period, so one comet leaves just before the
// next one starts.
#define COMET_LEAD16   48          // soft front, in 1/16 LED (3 LEDs)
#define COMET_TAIL16   192         // fading tail, in 1/16 LED (12 LEDs)
#define HALF_LEDS      ((NUM_LEDS + 1) / 2)   // centre to one end, 18 LEDs
#define COMET_START_MS 560         // travel time until the flasher has been measured
#define COMET_MIN_MS   380
#define COMET_MAX_MS   900
#define FRAME_MS       4           // redraw interval while something moves or fades

#define BLOOM_MS       90          // brake pressed: red bursts from the centre to the ends (0 = off)
#define RELEASE_MS     500         // brake released: ripple from the centre back to tail light

// ---------------------------------------------------------------- tail light effects
#define TAIL_FRAME_MS  12          // redraw interval of the shimmering tail light
#define SHIMMER        66          // how much the ends shimmer, 0..127 (0 = steady)
#define STEADY_LEDS    15          // LEDs in the centre that never shimmer
#define TURN_DIM       10          // turn side while indicating, % of normal tail light as
                                   // the eye sees it (100 = no dimming)
#define HANDOFF_MS     450         // turn side dims, or flows back, in this time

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
enum : uint8_t { S_NONE, S_TAIL, S_BRAKE, S_SWEEP, S_TURN_BRAKE };
static uint8_t  shown = S_NONE;    // what is currently on the strip

// indicator pulse detection
static bool     prevL, prevR;
static bool     aliveL, aliveR;    // pulses seen within IND_TIMEOUT_MS
static uint32_t lastL, lastR;

// indicator animation
static bool     sweeping;
#define DIR_LEFT  1                // centre -> left end
#define DIR_RIGHT 2                // centre -> right end
#define DIR_BOTH  3                // hazards: centre -> both ends
static uint8_t  sweepDir;
static uint8_t  sweepSpan;         // LEDs the comet crosses: half the strip, or TURN_LEDS if braking
static uint16_t sweepMs = COMET_START_MS;
static uint32_t sweepStart;
static uint32_t lastEdge;          // for measuring the flasher period
static uint32_t lastFrame;

// brake pattern
static bool     brakeActive;
static uint8_t  brakeIdx;
static uint32_t brakeT;
static bool     brakeSolid;        // held long enough, pattern finished
static bool     brakeHeld;         // debounced input
static uint32_t brakeSeen;         // last time the input was active
static uint32_t brakePress;        // start of the current or last press
static bool     tapArmed;          // the last press can be the first of a double tap
static bool     alerting;          // double-tap flashes running
static uint32_t alertStart;
static bool     brakeDrawn;        // ON/OFF phase currently on the strip

// brake bloom and release ripple
static bool     blooming;
static uint32_t bloomStart;
static bool     releasing;
static uint8_t  releaseFrom;       // seen brightness when the brake was released
static uint32_t releaseStart;

// tail light effects
static uint16_t dimL, dimR;        // turn side dimming, 0..HANDOFF_MS
static uint32_t dimT;
static int16_t  dimPosL, dimPosR;  // the same as a position in 1/16 LED
static uint8_t  phase1, phase2;    // two slow waves that make the shimmer

#if STARTUP_SHOW
static bool     showing = true;
#endif

// ---------------------------------------------------------------- helpers
// Gamma (square law): brightness as the eye sees it -> LED value. The eye notices small
// changes in dim light far more than in bright light, so every fade in brightness is
// worked out in seen brightness and converted last.
static inline uint8_t gam(uint8_t v) { return ((uint16_t)v * v + v) >> 8; }

// The reverse, for constants: LED value -> seen brightness (worked out by the compiler)
static constexpr uint8_t seen(uint8_t led, uint8_t v = 0) {
  return (v == 255 || (((uint16_t)v * v + v) >> 8) >= led) ? v : seen(led, v + 1);
}
static constexpr uint8_t TAIL_SEEN    = seen(TAIL_R);
static constexpr uint8_t AMBER_R_SEEN = seen(AMBER_R);
static constexpr uint8_t AMBER_G_SEEN = seen(AMBER_G);
static constexpr uint8_t DIM_SEEN     = (uint16_t)TAIL_SEEN * TURN_DIM / 100;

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

// Position x along a ramp of the given length -> 0..255
static uint8_t ramp(int16_t x, uint16_t len) {
  if (x <= 0) return 0;
  if ((uint16_t)x >= len) return 255;
  while (len > 257) { len >>= 1; x >>= 1; }       // keeps the maths in fast 16 bits
  return ((uint16_t)x * 255) / len;
}

// Even-looking fade from tail red (seen brightness) to amber
static uint32_t tailToAmber(uint8_t tail, uint8_t v) {
  return Adafruit_NeoPixel::Color(gam(blend(tail, AMBER_R_SEEN, v)),
                                  gam(blend(0, AMBER_G_SEEN, v)), 0);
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

// Distance of position p from the centre, in 1/16 LED
#define HALF16   ((NUM_LEDS - 1) * 8)             // centre to end
#define EDGE16   96                               // soft edge, 6 LEDs
static int16_t fromCentre(uint8_t p) {
  const int8_t c = (int8_t)(2 * p - (NUM_LEDS - 1));
  return (int16_t)(c < 0 ? -c : c) * 8;
}

// Front that covers the half strip (plus its own soft edge) in dur ms
static int16_t waveFront(uint16_t t, uint16_t dur, uint16_t extra) {
  if (t >= dur) return HALF16 + extra;
  return ((uint32_t)t * (HALF16 + extra)) / dur;
}

// ---------------------------------------------------------------- tail light effects
#define DIM_EDGE16  64                            // soft edge of the hand-off, 4 LEDs

// Once per loop: the turn side dims while its indicator is active, then flows back
static void updateDimming(uint32_t now) {
  const uint8_t dt = min(now - dimT, (uint32_t)50);
  if (!dt) return;
  dimT = now;
  const bool onL = aliveL || (sweeping && (sweepDir & DIR_LEFT));
  const bool onR = aliveR || (sweeping && (sweepDir & DIR_RIGHT));
  dimL = onL ? min(dimL + dt, HANDOFF_MS) : (dimL > dt ? dimL - dt : 0);
  dimR = onR ? min(dimR + dt, HANDOFF_MS) : (dimR > dt ? dimR - dt : 0);
}

// Once per frame
static void beginTail(uint32_t now) {
  phase1  = now / 9;                              // one wave every 2.3 s
  phase2  = now / 14;                             // one wave every 3.6 s
  dimPosL = ((uint32_t)dimL * (TURN_LEDS * 16 + DIM_EDGE16)) / HANDOFF_MS;
  dimPosR = ((uint32_t)dimR * (TURN_LEDS * 16 + DIM_EDGE16)) / HANDOFF_MS;
}

static uint8_t wave(uint8_t ph) { return ease(ph < 128 ? ph * 2 : (255 - ph) * 2); }

// Tail light at position p, as seen brightness
static uint8_t tailAt(uint8_t p) {
  uint8_t v = TAIL_SEEN;
#if SHIMMER
  const uint8_t w = ramp(fromCentre(p) - STEADY_LEDS * 8, (NUM_LEDS - STEADY_LEDS) * 8);
  if (w) {
    const int16_t s = (((uint16_t)wave(phase1 + p * 23) + wave(phase2 - p * 37)) >> 1) - 128;
    v = constrain((int16_t)v + (((s * SHIMMER) / 128) * (int16_t)w) / 256, 0, 255);
  }
#endif
  // the end of the strip dims first and comes back last
  if (dimPosL && p < TURN_LEDS)
    v = blend(v, DIM_SEEN, ramp(dimPosL - (int16_t)p * 16, DIM_EDGE16));
  if (dimPosR && p >= NUM_LEDS - TURN_LEDS)
    v = blend(v, DIM_SEEN, ramp(dimPosR - (int16_t)(NUM_LEDS - 1 - p) * 16, DIM_EDGE16));
  return v;
}

static inline uint32_t red(uint8_t seenLevel) { return (uint32_t)gam(seenLevel) << 16; }

// Comet position in 1/16 LED: glides in, speeds up a little, glides out
static int16_t cometPos(uint16_t el, uint16_t path) {
  const uint32_t u = ((uint32_t)el * 1024) / sweepMs;              // 0..1024
  const uint32_t e = (((u * u) >> 10) * (3072 - 2 * u)) >> 10;     // S-curve of u
  return ((u + e) * path) >> 11;
}

static void drawSweep(uint16_t el, bool brake, bool brakeOn) {
  const int16_t pos = cometPos(el, (sweepSpan - 1) * 16 + COMET_LEAD16 + COMET_TAIL16);

  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    const uint8_t p = fromLeft(i);
    if (brake && !inTurnZone(p)) {
      strip.setPixelColor(i, brakeOn ? C_BRAKE : C_BRAKE_OFF);
      continue;
    }

    // distance from where the comet starts, negative = outside its path
    const int8_t toLeft  = (int8_t)(sweepSpan - 1) - (int8_t)p;
    const int8_t toRight = (int8_t)p - (int8_t)(NUM_LEDS - sweepSpan);
    int8_t d;
    if (sweepDir == DIR_LEFT)        d = toLeft;
    else if (sweepDir == DIR_RIGHT)  d = toRight;
    else                             d = max(toLeft, toRight);

    uint8_t v = 0;
    if (d >= 0) {
      const int16_t x = pos - (int16_t)d * 16;
      if (x > COMET_LEAD16) v = 255 - ramp(x - COMET_LEAD16, COMET_TAIL16);
      else                  v = ease(ramp(x, COMET_LEAD16));
    }
    strip.setPixelColor(i, tailToAmber(tailAt(p), v));
  }
  strip.show();
}

#if STARTUP_SHOW
// Colour wheel. r + g + b is always 255, so a full rainbow draws no more current
// than one colour at full brightness.
static void wheel(uint8_t h, uint8_t &r, uint8_t &g, uint8_t &b) {
  if (h < 85)       {           r = 255 - h * 3; g = h * 3;       b = 0; }
  else if (h < 170) { h -= 85;  r = 0;           g = 255 - h * 3; b = h * 3; }
  else              { h -= 170; r = h * 3;       g = 0;           b = 255 - h * 3; }
}

#define SHOWTAIL16 160                            // comet tail, 10 LEDs

static void drawShow(uint16_t el) {
  const uint8_t hueShift = el / 5;
  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    const int16_t d16 = fromCentre(i);
    uint8_t r, g, b, v;

    if (el < SHOW_COMET_MS) {
      // head runs from the end to the centre, tail fades out behind it
      int16_t behind = waveFront(el, SHOW_COMET_MS, SHOWTAIL16) - (HALF16 - d16);
      v = (behind < 0) ? 0 : 255 - ramp(behind, SHOWTAIL16);
      wheel(135 + ramp(behind, SHOWTAIL16) / 4, r, g, b);   // cyan head, violet tail
    } else {
      const uint16_t t = el - SHOW_COMET_MS;
      v = ease(ramp(waveFront(t, SHOW_BURST_MS, EDGE16) - d16, EDGE16));
      wheel((uint8_t)(d16 / 2) - hueShift, r, g, b);
    }
    v = gam(v);
    r = blend(0, r, v);
    g = blend(0, g, v);
    b = blend(0, b, v);

    if (el >= SHOW_COMET_MS + SHOW_BURST_MS + SHOW_FLOW_MS) {
      const uint16_t t = el - (SHOW_COMET_MS + SHOW_BURST_MS + SHOW_FLOW_MS);
      v = ease(ramp(waveFront(t, SHOW_RED_MS, EDGE16) - d16, EDGE16));
      r = blend(r, gam(tailAt(fromLeft(i))), v);
      g = blend(g, 0, v);
      b = blend(b, 0, v);
    }
    strip.setPixelColor(i, r, g, b);
  }
  strip.show();
}
#endif

// Tail light. When the brake is released, the drop to tail level ripples out from the centre
static void showTail(uint32_t now) {
  if (shown == S_BRAKE) {
    releasing    = true;
    releaseStart = now;
  } else if (shown != S_TAIL) {
    releasing = false;
  }
  if (releasing && (now - releaseStart) >= RELEASE_MS) releasing = false;
  if (shown == S_TAIL && (now - lastFrame) < (releasing ? FRAME_MS : TAIL_FRAME_MS)) return;

  lastFrame = now;
  shown     = S_TAIL;
  beginTail(now);
  const int16_t front = releasing ? waveFront(now - releaseStart, RELEASE_MS, EDGE16) : 0;
  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    const uint8_t p = fromLeft(i);
    uint8_t v = tailAt(p);
    if (releasing) v = blend(releaseFrom, v, ease(ramp(front - fromCentre(p), EDGE16)));
    strip.setPixelColor(i, red(v));
  }
  strip.show();
}

// Debounces the brake input and watches for a double tap
static bool readBrake(uint32_t now) {
  if (IN_LOW(BIT_BRAKE)) {
    brakeSeen = now;
    if (!brakeHeld) {
      brakeHeld = true;
      if (tapArmed && (now - brakePress) <= DOUBLE_TAP_MS) {
        tapArmed   = false;
        alerting   = true;
        alertStart = now;
        blooming   = false;                       // the flashes must be crisp
      } else {
        tapArmed   = true;
        blooming   = BLOOM_MS > 0;
        bloomStart = now;
      }
      brakePress = now;
    }
  } else if (brakeHeld && (now - brakeSeen) >= BRAKE_DEBOUNCE_MS) {
    brakeHeld = false;
  }
  return brakeHeld;
}

// Runs the brake light. Returns true in an ON phase.
static bool brakePhase(bool pressed, uint32_t now) {
  if (alerting) {
    const uint32_t t = now - alertStart;
    if (t < ALERT_MS) return !(((uint16_t)t / ALERT_HALF_MS) & 1);
    alerting    = false;
    brakeActive = false;                          // still held: start the pattern again
  }
  if (!pressed) {
    brakeActive = false;
    return false;
  }
  if (!brakeActive) {
    brakeActive = true;
    brakeSolid  = false;
    brakeIdx    = 0;
    brakeT      = now;
  } else if (!brakeSolid) {
    const uint16_t dur = pgm_read_word(&BRAKE_SEQ[brakeIdx]);
    if ((now - brakeT) >= dur) {
      brakeT += dur;                              // no drift
      if (++brakeIdx >= BRAKE_SEQ_LEN) {
        brakeIdx   = 0;                           // back to ON
        brakeSolid = BRAKE_SOLID_MS && (now - brakePress) >= BRAKE_SOLID_MS;
      }
    }
  }
  return !(brakeIdx & 1);                         // even index = ON
}

// Brake light on the whole strip, or beside the turn side while an indicator is active
static void showBrake(uint32_t now, bool on, bool turning) {
  if (blooming && (now - bloomStart) >= BLOOM_MS) {
    blooming = false;
    shown    = S_NONE;                            // redraw at full brightness
  }
  const uint8_t want = turning ? S_TURN_BRAKE : S_BRAKE;
  const bool moving  = turning || blooming;
  if (shown == want && brakeDrawn == on &&
      (!moving || (now - lastFrame) < (blooming ? FRAME_MS : TAIL_FRAME_MS))) return;

  lastFrame = now;
  beginTail(now);
  const uint32_t c = on ? C_BRAKE : C_BRAKE_OFF;
  // the centre is at full brightness from the first frame
  const int16_t front = EDGE16 + waveFront(now - bloomStart, BLOOM_MS, 0);
  for (uint8_t i = 0; i < NUM_LEDS; i++) {
    const uint8_t p = fromLeft(i);
    if (turning && inTurnZone(p))   strip.setPixelColor(i, red(tailAt(p)));
    else if (blooming && !turning)
      strip.setPixelColor(i, red(blend(tailAt(p), 255, ramp(front - fromCentre(p), EDGE16))));
    else                            strip.setPixelColor(i, c);
  }
  strip.show();
  shown       = want;
  brakeDrawn  = on;
  releaseFrom = on ? 255 : TAIL_SEEN;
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
  const bool pressed = readBrake(now);
  const bool brakeOn = brakePhase(pressed, now);
  const bool brake   = pressed || alerting;       // brake light in use

  // ---- indicator pulse detection with timeout
  if (lowL) { lastL = now; aliveL = true; }
  else if (aliveL && (now - lastL) >= IND_TIMEOUT_MS) aliveL = false;

  if (lowR) { lastR = now; aliveR = true; }
  else if (aliveR && (now - lastR) >= IND_TIMEOUT_MS) aliveR = false;

  const bool edgeL = lowL && !prevL;
  const bool edgeR = lowR && !prevR;
  prevL = lowL;
  prevR = lowR;

  // ---- match the comet to the flasher speed (15/16 of the period)
  if (edgeL || edgeR) {
    const uint32_t period = now - lastEdge;
    if (period > HAZARD_SYNC_MS) lastEdge = now;   // left + right of one hazard pulse count once
    if (period >= 250 && period <= 1100)
      sweepMs = constrain((uint16_t)period - (uint16_t)period / 16, COMET_MIN_MS, COMET_MAX_MS);
  }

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

  // ---- start a comet on a new pulse (ignored while one is running, so a
  //      comet always runs to completion even if the input goes inactive)
  if (!sweeping) {
    const bool steady = (now - sweepStart) >= STEADY_REPEAT_MS;
    if (edgeL || edgeR || ((lowL || lowR) && steady)) {
      sweeping    = true;
      sweepDir    = (lowL ? DIR_LEFT : 0) | (lowR ? DIR_RIGHT : 0);
      sweepStart  = now;
      sweepSpan   = brake ? TURN_LEDS : HALF_LEDS;
      lastFrame   = now - FRAME_MS;              // draw first frame immediately
    }
  }

  updateDimming(now);

  // ---- priority 1: indicator comet
  if (sweeping) {
    const uint16_t el = (uint16_t)(now - sweepStart);
    // the two hazard inputs can arrive a few ms apart
    if (el < HAZARD_SYNC_MS && lowL && lowR) sweepDir = DIR_BOTH;
    if (el >= sweepMs) {
      sweeping = false;                          // fall through to idle logic
    } else {
      if ((now - lastFrame) >= FRAME_MS) {
        lastFrame = now;
        beginTail(now);
        drawSweep(el, brake, brakeOn);
        shown = S_SWEEP;
      }
      return;
    }
  }

  // ---- priority 2: brake. While an indicator is active the turn side stays with it
  if (brake) {
    showBrake(now, brakeOn, aliveL || aliveR);
    return;
  }

  // ---- priority 3: tail light
  showTail(now);
}
