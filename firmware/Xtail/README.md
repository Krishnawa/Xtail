# Xtail tail light firmware

Runs on the ATtiny85 of the Xtail board (Rev A) and drives one row of 35 WS2812 LEDs as startup show, tail light, brake light and left/right indicators.

## What the lights do

| Situation | Lights |
|---|---|
| Ignition on | 2.6 s show: comets run from both ends to the centre, a rainbow opens outwards and flows, then tail red spreads from the centre |
| Riding | Whole strip red at 50 % |
| Left or right indicator | Amber sweep towards the turn side on every flasher pulse, then a soft fade back to red |
| Hazards (left + right) | Amber sweep from the centre to both ends |
| Brake | Two bursts of three quick red flashes (about 0.7 s), then solid bright red while held |
| Brake released | Soft fade back to the tail light |
| Brake while indicating | The 12 LEDs on the turn side keep indicating, the other 23 are solid bright red |
| Brake during hazards | 12 LEDs at each end keep indicating, the 11 in the middle are solid bright red |

The startup show stops at once if the brake or an indicator is used.

## Wiring

| Signal | Board connector | ATtiny85 | U3 pin |
|---|---|---|---|
| Left input, 12 V | J2 `L` | PB1 | 12 |
| Right input, 12 V | J2 `R` | PB2 | 14 |
| Brake input, 12 V | J2 `B` | PB3 | 2 |
| LED data | J3 `D_O` | PB4 | 5 |

The optocouplers invert the inputs: 12 V on the wire reads as LOW on the pin.

## Flashing

1. In the Arduino IDE, install an ATtiny85 core (ATtinyCore or the damellis core) and the Adafruit NeoPixel library.
2. Open `Xtail.ino` and select ATtiny85 with the **8 MHz internal** clock.
3. Connect an ISP programmer to the 6-pin header J4.
4. Take 12 V off the left and right inputs. They share pins with the programmer.
5. Run **Burn Bootloader** once. This sets the clock; a new chip runs at 1 MHz, which is too slow for WS2812 LEDs.
6. Upload with **Upload Using Programmer**.

## Settings (top of `Xtail.ino`)

| Setting | Default | Meaning |
|---|---|---|
| `NUM_LEDS` | 35 | LEDs in the strip |
| `INDEX0_IS_LEFT` | 1 | Set to 0 if left and right are swapped |
| `TURN_LEDS` | 12 | LEDs per side that keep indicating while braking |
| `STARTUP_SHOW` | 1 | 0 turns the startup show off |
| `BRAKE_PATTERN` | 2 | Strobe rhythm, 0 to 2 |
| `BRAKE_REPEATS` | 2 | Flash bursts before the brake stays solid; 0 = keep flashing for as long as it is held |
| `STEP_MS`, `SOFT_W` | 5, 8 | Sweep speed and softness of its front edge |

Keep the full sweep (`SWEEP_TOTAL_MS`, now 425 ms) under 500 ms, or a fast flasher will have pulses skipped.

## Testing so far

Simulated as an ATtiny85 at 8 MHz with a stand-in for the NeoPixel library. Not yet tested on the real board.
