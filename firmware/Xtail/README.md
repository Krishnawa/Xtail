# Xtail tail light firmware

Runs on the ATtiny85 of the Xtail board (Rev A) and drives one row of 35 WS2812 LEDs as startup show, tail light, brake light and left/right indicators.

## What the lights do

| Situation | Lights |
|---|---|
| Ignition on | 2.6 s show: comets run from both ends to the centre, a rainbow opens outwards and flows, then tail red spreads from the centre |
| Riding | Whole strip red at about 12 %, steady in the centre with a clear shimmer towards both ends |
| Left or right indicator | On every flasher pulse, an amber comet with a fading tail floats from the centre to the end on the turn side. The other half stays tail light. The red on the 14 LEDs at that end goes out, so only the amber shows there |
| Indicator off | The tail light flows back into those LEDs, towards the end of the strip |
| Hazards (left + right) | Two amber comets float from the centre to both ends |
| Brake | Red bursts from the centre to both ends in 0.09 s, then stays bright with a short dip to tail level about every half second. After about 3 s held, it stays solid |
| Brake pressed twice within 2 s | 8 fast flashes (0.8 s) as a warning, then the normal brake light if the brake is still held |
| Brake released | The drop back to the tail light ripples from the centre to both ends in 0.5 s |
| Brake while indicating | The 14 LEDs on the turn side keep indicating, the other 21 are the brake light |
| Brake during hazards | 14 LEDs at each end keep indicating, the 7 in the middle are the brake light |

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
5. Run **Burn Bootloader** once to set the clock fuses.
6. Upload with **Upload Using Programmer**.

The sketch also switches a new chip from 1 MHz to 8 MHz by itself, and it won't compile with any other clock selected.

## If the strip stays full white

White means the LEDs read every bit as 1, usually because the chip runs slower than the code expects.

1. Check that the clock in the Tools menu is **8 MHz internal**, then upload again.
2. Turn the power off, unplug the data wire from J3 and turn the power on. If the strip is still white, the cause is the strip or its wiring, not the code.
3. Check that data goes to the strip's **DIN** end, not DOUT.

Don't leave the strip full white for long. 35 LEDs can draw about 2 A that way, which is the limit of the board's 5 V regulator.

## Settings (top of `Xtail.ino`)

| Setting | Default | Meaning |
|---|---|---|
| `NUM_LEDS` | 35 | LEDs in the strip |
| `INDEX0_IS_LEFT` | 1 | Set to 0 if left and right are swapped |
| `TURN_LEDS` | 14 | LEDs per side that keep indicating while braking, and whose red dims while indicating. With the strip wrapped around the tail and about 13 LEDs facing back, 14 puts about 3 of them on the turn side |
| `STARTUP_SHOW` | 1 | 0 turns the startup show off |
| `TAIL_R` | 32 | Tail light brightness, 0 to 255 (32 is about 12 %) |
| `BRAKE_PATTERN` | 0 | Brake rhythm: 0 = solid with a short dip, 1 = F1 style, 2 = triple pulse |
| `BRAKE_SOLID_MS` | 3000 | Time held before the brake stays solid; 0 = never |
| `BLOOM_MS` | 90 | Time for the brake to burst from the centre to the ends; 0 = whole strip at once |
| `RELEASE_MS` | 500 | Length of the ripple when the brake is released, in ms |
| `SHIMMER` | 66 | Strength of the shimmer at the ends, 0 to 127; 0 = steady |
| `TURN_DIM` | 10 | Turn side while indicating, in % of the normal tail light as the eye sees it; 100 = no dimming. With `TAIL_R` at 32, 10 is so low that the red is off |
| `DOUBLE_TAP_MS` | 2000 | Longest time from the start of one press to the start of the next, in ms; 0 = no warning flash |
| `COMET_LEAD16`, `COMET_TAIL16` | 48, 192 | Length of the comet's soft front and fading tail, in 1/16 LED |

The comet's speed follows your bike's flasher: the code measures the time between pulses and fits one comet into each.

## Testing so far

The 8 MHz clock, the LED output and the floating indicator work on the real board. The indicator starting from the centre, brake burst and ripple, solid brake after 3 s, double-tap flash, shimmer, indicator dimming and gamma-corrected fades have been tested only in simulation.
