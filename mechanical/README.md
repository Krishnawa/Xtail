# Dakar-style parts for the Hero Xpulse 200 4V

Design files for the two mechanical parts of the build:

- [Front frame](#front-frame): a welded steel frame that holds the windshield, headlight, two small lamps, meter, indicators and GPS on the fork.
- [Tail tidy](#tail-tidy): a PVC sheet part for the back, made for the Xtail LED light.

The build is explained in two blog posts: [Part 1, the headlight](https://krishnawa.github.io/posts/Dakar-Xpulse-Part-1-Headlight/) and [Part 2, the tail light](https://krishnawa.github.io/posts/Dakar-Xpulse-Part-2-Tail-Light/).

> [!WARNING]
> **The front frame has not been welded or road tested yet.** Its strength was checked on a computer only, for hard bumps and wind, assuming good welds. A crash and long vibration were not checked. It sits above the front wheel and close to the brake hose, so a broken weld can make you fall. Measure your own bike first, and let a good mechanic or welder check the frame before you ride. You build and use these parts at your own risk.

## Front frame

| File | What it is for |
|---|---|
| [front-frame-plan.pdf](front-frame/pdf/front-frame-plan.pdf) | The full plan: bolts, cutting, welding and fitting, with a picture for each step. The last 2 pages are the real-size patterns |
| [real-size-patterns.pdf](front-frame/pdf/real-size-patterns.pdf) | Only the 2 pattern pages. Print at 100 % and check the 100 mm line |
| [welding-guide.pdf](front-frame/pdf/welding-guide.pdf) | First steps with a gasless MIG welder |
| [front-frame.step](front-frame/cad/front-frame.step) | 3D model for any CAD program, one body for each part |
| [front-frame.stl](front-frame/cad/front-frame.stl) | 3D model for viewing. Do not 3D print this frame for use on a bike |
| [dxf/](front-frame/cad/dxf) | One DXF for each flat part, for laser cutting. The file name has the thickness and the quantity |
| [front_frame.py](front-frame/cad/front_frame.py) | The source of the STEP, STL and DXF files. Change a size and run it again |

The PDF drawings and `front_frame.py` are separate. If you change a size in the script, the PDF does not change.

### What to buy

| Item | Need | Buy |
|---|---|---|
| Square tube 16 x 16 mm, 1.6 mm wall, black mild steel | 1 m | 1.5 m |
| Flat bar 25 x 5 mm, black mild steel | 1.1 m | 1.5 m |
| Flat bar 25 x 3 mm, black mild steel | 0.5 m | 1 m |
| M6 x 25 bolt, class 8.8, for the lower fork holes | 2 | 2 |
| M6 x 30 bolt, for the windshield bottom | 4 | 4 |
| M6 lock nut | 4 | 6 |
| M6 big washer, 18 mm outside | 16 | 20 |
| M6 rubber washer | 12 | 12 |
| M5 threaded rod | 22 cm | 30 cm |
| M5 lock nut | 4 | 6 |
| Aluminium pipe, 10 mm outside, M5 rod slides inside | 13 cm | 20 cm |
| Black cable ties | about 15 | 40 |
| Wire cover pipe, 10 mm | 1 m | 1 m |

Also blue thread locker, metal primer, black paint, and drill bits 3, 5.5, 6.5, 7, 8.5 and 10.5 mm. The two original upper fork bolts are used again. The lamps, the meter and the indicators use their own bolts.

### Check these on your bike

- **Fork:** the frame is 190 mm wide, outside to outside. Measure with the original headlight bracket fitted.
- **Fork bolts:** M6 only. A 1/4 inch bolt looks almost the same and damages the thread.
- **Meter:** the plug cut-out (44 x 12.5 mm) and the bolt length (13 mm of free thread) were guessed from photos.
- **Indicators:** the 10.5 mm hole is not confirmed. Measure the thread first.
- **Lamps and windshield:** the tabs and plates fit the parts on one bike. Yours may be different.
- **15 x 15 mm tube** also works. Keep 190 mm outside to outside and keep the front face of the tube where it is drawn. The long side of part 9 becomes 80 mm.

## Tail tidy

| File | What it is for |
|---|---|
| [tail-tidy-template-A4.pdf](tail-tidy/tail-tidy-template-A4.pdf) | Real-size template on 3 A4 sheets, numbered 5, 6 and 7. Print at 100 % and tape them together |
| [tail-tidy-template.dxf](tail-tidy/tail-tidy-template.dxf) | The same shape for CAD |
| [make_template.py](tail-tidy/make_template.py) | The source of the template. Change a size and run it again |
| [led-light-fit-A4.pdf](tail-tidy/led-light-fit-A4.pdf) | How the 35 LED strip and its 17 x 8 mm silicone profile go round the tip |
| [make_light_fit.py](tail-tidy/make_light_fit.py) | The source of the light drawing |

**Cut it in cardboard first.** Only the 105 mm between the two middle holes was measured. The other sizes are estimates from photos. On my bike the middle holes on the template sat about 30 mm too far back, so mark the holes from your own bike.

The light drawing is for a flat tip. If you fold the sides down, the mount must change a little.

**Never laser cut PVC.** It gives off toxic fumes. Cut it by hand, or laser cut another material.

## Run the scripts

```sh
pip install cadquery ezdxf reportlab
python3 front-frame/cad/front_frame.py
cd tail-tidy
python3 make_template.py
python3 make_light_fit.py
```

## Licence

[CERN-OHL-P v2](../LICENSE). You can use, change, make and sell these designs. Keep the licence and the credit to Krishnawa.
