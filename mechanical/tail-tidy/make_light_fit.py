"""Xpulse tail tidy, WIDE TIP version: how the LED strip, in its silicone profile, fits under the tail (all sizes in mm).

Uses the shape in make_template.py in this folder. Run:  python3 make_light_fit.py
"""
import math
import os
import sys
from reportlab.lib.units import mm
from reportlab.pdfgen import canvas

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_template as T

# ---- GIVEN ----
LEDS = 35
LEDS_PER_M = 144
TUBE_W, TUBE_D = 17.0, 8.0   # silicone profile: wide lit face, and depth
# ---- ESTIMATED: check on the real parts ----
STRIP_W = 12.0      # width of the LED tape
SHEET = 3.0         # PVC thickness
TAPE_BACK = 1.5     # back of the profile to the LED tape inside it
TIE_ROOM = 5.0      # lip above the profile, for the cable tie holes
RIB_H = TUBE_W + TIE_ROOM + 1   # height of the upright PVC lip
INSET = 12.0        # tail edge to the LED tape
CORNER_R = 40.0     # tightest curve of the LED tape
END = 10.0          # profile and lip past the last LED, each end
TIE_GAPS = (3.5, 10.5, 16.5)    # cable ties, counted in LEDs from the centre (between two LEDs)

PITCH = 1000 / LEDS_PER_M
LENGTH = LEDS * PITCH
LED_RED, PVC, PVC2 = (.85, .1, .1), (.97, .97, .96), (.86, .87, .88)
GREY, BLACK, BLUE = T.GREY, (0, 0, 0), T.BLUE
text, dim = T.text, T.dim


def width_at(y):
    """Full width of the tail at y."""
    return 2 * max(a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1])
                   for a, b in zip(T.RIGHT, T.RIGHT[1:])
                   if a[1] != b[1] and min(a[1], b[1]) <= y <= max(a[1], b[1]))


def light_half():
    """Right half of the LED line, from the centre of the tip forwards."""
    def shift(a, b):
        d = math.dist(a, b); nx, ny = (b[1] - a[1]) / d, -(b[0] - a[0]) / d
        if nx * a[0] + ny * (a[1] - 200) > 0: nx, ny = -nx, -ny
        return (a[0] + nx * INSET, a[1] + ny * INSET), (b[0] + nx * INSET, b[1] + ny * INSET)

    def cross(l1, l2):
        (x1, y1), (x2, y2), (x3, y3), (x4, y4) = *l1, *l2
        d = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4)
        a, b = x1 * y2 - y1 * x2, x3 * y4 - y3 * x4
        return (a * (x3 - x4) - (x1 - x2) * b) / d, (a * (y3 - y4) - (y1 - y2) * b) / d
    tip = shift((T.TIP_WIDTH / 2, T.BODY_LENGTH - 27), (0, T.BODY_LENGTH))
    side = shift((width_at(310) / 2, 310), (width_at(210) / 2, 210))
    corner = cross(tip, side)
    nose = cross(tip, ((0, 0), (0, 1)))
    left = (-corner[0], corner[1])
    n = T.fillet(left, nose, corner, 60, 40)
    pts = n[20:] + T.fillet(nose, corner, side[1], CORNER_R, 40) + [side[1]]
    return [(0, pts[0][1])] + pts[1:]


HALF = light_half()


def at(s):
    """Point and outward direction at distance s along the LED line (0 = tip centre)."""
    left, d = abs(s), 0
    for a, b in zip(HALF, HALF[1:]):
        d = math.dist(a, b)
        if d and left <= d:
            break
        left -= d
    k = left / d
    x, y = a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k
    nx, ny = -(b[1] - a[1]) / d, (b[0] - a[0]) / d
    return (x, y, nx, ny) if s >= 0 else (-x, y, -nx, ny)


def line(a, b, step=2.0):
    n = max(2, round((b - a) / step))
    return [at(a + (b - a) * i / n) for i in range(n + 1)]


LED_S = [(i - (LEDS - 1) / 2) * PITCH for i in range(LEDS)]
RIB = line(-LENGTH / 2 - END, LENGTH / 2 + END)
FACING_BACK = sum(at(s)[3] >= math.cos(math.radians(45)) for s in LED_S)


SIDE_EACH = (LEDS - FACING_BACK) // 2


FRONT = TUBE_D - TAPE_BACK       # LED tape to the lit face
ZT0 = -SHEET - TIE_ROOM          # top and bottom of the profile
ZT1 = ZT0 - TUBE_W
ZLED = (ZT0 + ZT1) / 2
SILICONE, TIE = (1, .9, .88), (.25, .25, .28)
TIES = [sg * g * PITCH for g in TIE_GAPS for sg in (-1, 1)]


def off(p, d):
    """Point p of the LED line moved outwards by d."""
    return p[0] + d * p[2], p[1] + d * p[3]


LIP = [off(p, -TAPE_BACK) for p in RIB]
LIP_IN = [off(p, -TAPE_BACK - SHEET) for p in RIB]
LIT = [off(p, FRONT) for p in RIB]
LIP_LEN = sum(math.dist(a, b) for a, b in zip(LIP, LIP[1:]))


def lip_pos(s):
    """Distance along the flat lip, from its centre, of LED-line position s."""
    q = [off(p, -TAPE_BACK) for p in line(0, abs(s), .5)]
    return math.copysign(sum(math.dist(a, b) for a, b in zip(q, q[1:])), s)


def poly(c, pts, fill=None, stroke=BLACK, w=.5):
    p = c.beginPath()
    for i, (x, y) in enumerate(pts):
        (p.lineTo if i else p.moveTo)(x * mm, y * mm)
    p.close()
    if fill: c.setFillColorRGB(*fill)
    if stroke: c.setStrokeColorRGB(*stroke); c.setLineWidth(w); c.setDash()
    c.drawPath(p, fill=bool(fill), stroke=bool(stroke))


def seg(c, x1, y1, x2, y2, col=BLACK, w=.5, dash=None):
    c.setStrokeColorRGB(*col); c.setLineWidth(w)
    c.setDash(*dash) if dash else c.setDash()
    c.line(x1 * mm, y1 * mm, x2 * mm, y2 * mm); c.setDash()


def note(c, px, py, tx, ty, s, align="l"):
    """Label with a leader line ending in a dot."""
    seg(c, px, py, tx + (-1.5 if align == "l" else 1.5), ty + 1, BLACK, .4)
    c.setFillColorRGB(0, 0, 0); c.circle(px * mm, py * mm, .6 * mm, fill=1, stroke=0)
    for i, row in enumerate(s.split("\n")):
        text(c, tx, ty - 4 * i, row, 9, align=align)


def iso(c, ox, oy, k, below):
    """Isometric view from behind. Returns the projection."""
    r = 1 / math.sqrt(2)
    e = math.asin(math.tan(math.radians(30))) * (-1 if below else 1)
    se, ce = math.sin(e), math.cos(e)

    def P(x, y, z):
        u = (y - x) * r if not below else (y - x) * r
        depth = -(x + y) * r                      # away from the camera
        return ox + u * k, oy + (depth * se + z * ce) * k
    near = lambda x, y, z: (x + y) * r * ce + z * se

    def sheet():
        o = T.OUTLINE
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(o, o[1:] + o[:1]))
        sg = 1 if area > 0 else -1
        walls = [(a, b) for a, b in zip(o, o[1:] + o[:1])
                 if sg * ((b[1] - a[1]) - (b[0] - a[0])) > 0]
        far, face = (-SHEET, 0) if not below else (0, -SHEET)
        poly(c, [P(x, y, far) for x, y in o], PVC2, BLACK, .5)
        for a, b in sorted(walls, key=lambda q: q[0][0] + q[0][1]):
            poly(c, [P(*a, 0), P(*b, 0), P(*b, -SHEET), P(*a, -SHEET)], PVC2, PVC2, .3)
        poly(c, [P(x, y, face) for x, y in o], PVC, BLACK, .8)
        for h in T.MAIN_HOLES + T.ARM_HOLES:
            q = [math.tau * i / 24 for i in range(24)]
            poly(c, [P(h[0] + T.HOLE_DIA / 2 * math.cos(a), h[1] + T.HOLE_DIA / 2 * math.sin(a), face)
                     for a in q], (.35, .35, .35), BLACK, .4)

    def rib():
        z0, z1 = -SHEET, -SHEET - RIB_H
        items = []

        def add(a, b, za, zb, col, edge=None, bias=0):
            q = [(*a, za), (*b, za), (*b, zb), (*a, zb)]
            items.append((sum(near(*v) for v in q) / 4 + bias, q, col, edge or col))

        def flat(a, b, bb, aa, z, col, bias=0):
            q = [(*a, z), (*b, z), (*bb, z), (*aa, z)]
            items.append((sum(near(*v) for v in q) / 4 + bias, q, col, col))
        for i in range(len(RIB) - 1):
            j = i + 1
            add(LIP[i], LIP[j], z0, z1, (.93, .93, .93))
            add(LIP_IN[i], LIP_IN[j], z0, z1, (.78, .79, .8))
            if RIB[i][2] + RIB[i][3] > 0: add(LIT[i], LIT[j], ZT0, ZT1, SILICONE, bias=1)
            if below:
                flat(LIP[i], LIP[j], LIP_IN[j], LIP_IN[i], z1, (.7, .71, .72), .02)
                flat(LIP[i], LIP[j], LIT[j], LIT[i], ZT1, (.93, .76, .74), .5)
        for s, w, h, col in [(s, 2.5, 2.5, LED_RED) for s in LED_S] + [(s, .9, TUBE_W / 2, TIE) for s in TIES]:
            p = at(s)
            if p[2] + p[3] <= 0: continue            # faces away from the camera
            x, y = off(p, FRONT + .2)
            q = [(x - i * w * p[3], y + i * w * p[2], ZLED + j * h)
                 for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            items.append((sum(near(*v) for v in q) / 4 + 6, q, col, col))
        for _, q, col, edge in sorted(items, key=lambda i: i[0]):
            poly(c, [P(*v) for v in q], col, edge, .3)
        # outline of the visible edges
        for pts, z in (((LIP_IN, z1), (LIT, ZT1)) if below else ((LIT, ZT1),)):
            q = [P(*v, z) for v, p in zip(pts, RIB) if below or p[2] + p[3] > 0]
            for a, b in zip(q, q[1:]): seg(c, *a, *b, BLACK, .5)
        p = RIB[-1]
        q = [P(*LIT[-1], ZT0), P(*LIT[-1], ZT1)]
        seg(c, *q[0], *q[1], BLACK, .5)
    if below: sheet(); rib()
    else: rib(); sheet()
    return P


def page_iso(c):
    c.setPageSize((210 * mm, 297 * mm))
    text(c, 15, 281, f"WIDE TIP: {LEDS} LEDs wrapped round the tail", 16, bold=True)
    text(c, 15, 274, "Isometric views, not to scale. The bike and the wires are left out.", 10)
    text(c, 15, 261, "From above and behind", 12, bold=True)
    P = iso(c, 86, 211, .32, False)
    x, y, *_ = at(20)
    note(c, *P(*off(at(20), FRONT), ZLED), 172, 170, "LEDs shine out\nunder the edge")
    note(c, *P(0, 170, 0), 140, 236, "PVC tail")
    note(c, *P(*T.MAIN_HOLES[0], 0), 118, 249, "Middle bolt hole (1 of 2)")
    note(c, *P(*T.ARM_HOLES[1], 0), 22, 192, "Arm bolt hole (1 of 2)")
    text(c, 15, 158, "From below and behind", 12, bold=True)
    P = iso(c, 86, 93, .32, True)
    x, y, *_ = at(24)
    note(c, *P(*off(at(24), FRONT), ZLED), 170, 148, f"{TUBE_W:g} x {TUBE_D:g} silicone\nprofile, lit face out")
    note(c, *P(*off(at(TIES[-1]), FRONT), ZLED), 95, 150, "Cable tie (1 of 6)", "r")
    x, y, nx, ny = at(-LENGTH / 2 + 12)
    note(c, *P(x - 3.5 * nx, y - 3.5 * ny, -SHEET - RIB_H), 150, 86, "Upright PVC lip, curved\nto follow the tip")
    note(c, *P(0, 170, -3), 125, 72, "Underside of the tail")
    y = 38
    for s in (f"{LEDS} LEDs at {LEDS_PER_M} per metre are {PITCH:.2f} mm apart, so the lit strip is {LENGTH:.0f} mm long.",
              f"Straight across near the tip there is only about {width_at(300):.0f} mm, so the light wraps round the tip.",
              f"About {FACING_BACK} LEDs face the back and {SIDE_EACH} face each side. The profile's diffused face blends the dots together.",
              "Drawn for a flat tip. Tail sizes except the 105 mm hole spacing are estimates, so test in cardboard first."):
        text(c, 15, y, s, 9.5); y -= 6
    c.showPage()


def tail(c, X, Y, ymin):
    p = c.beginPath(); p.rect(X(-150) * mm, Y(ymin) * mm, X(150) * mm - X(-150) * mm, Y(360) * mm - Y(ymin) * mm)
    c.saveState(); c.clipPath(p, stroke=0)
    poly(c, [(X(x), Y(y)) for x, y in T.OUTLINE], PVC, BLACK, .9)
    c.restoreState()
    w = width_at(ymin) / 2
    seg(c, X(-w), Y(ymin), X(w), Y(ymin), GREY, .5, (4, 3))


def lit(c, X, Y, k=1.0):
    """Plan view of the curved strip."""
    pg = lambda pts: [(X(x), Y(y)) for x, y in pts]
    poly(c, pg(LIT + LIP[::-1]), SILICONE, BLACK, .5)
    poly(c, pg(LIP + LIP_IN[::-1]), PVC2, BLACK, .5)
    for s in LED_S:
        p = at(s)
        poly(c, pg([(off(p, j)[0] - i * 2.5 * p[3], off(p, j)[1] + i * 2.5 * p[2])
                    for i, j in ((-1, .2), (1, .2), (1, 1.8), (-1, 1.8))]), LED_RED, None)
    for s in TIES:
        p = at(s)
        a, b = off(p, FRONT), off(p, -TAPE_BACK - SHEET)
        seg(c, X(a[0]), Y(a[1]), X(b[0]), Y(b[1]), TIE, 1.8 * k * mm)


def flat_view(c, X, Z, pos, width, faces):
    """Straight-on view: pos = across the page, faces = how squarely a point faces the viewer."""
    z0, z1 = -SHEET, -SHEET - RIB_H
    a, b = min(map(pos, LIP)), max(map(pos, LIP))
    poly(c, [(X(a), Z(z0)), (X(b), Z(z0)), (X(b), Z(z1)), (X(a), Z(z1))], PVC, BLACK, .5)
    a, b = min(map(pos, LIT)), max(map(pos, LIT))
    poly(c, [(X(a), Z(ZT0)), (X(b), Z(ZT0)), (X(b), Z(ZT1)), (X(a), Z(ZT1))], SILICONE, BLACK, .5)
    for s in TIES:
        p = off(at(s), FRONT)
        if faces(at(s)) > .2: seg(c, X(pos(p)), Z(ZT0), X(pos(p)), Z(ZT1), TIE, 1.4)
    for s in LED_S:
        p = at(s); h = 2.5 * faces(p)
        if h > 0:
            m = ZLED
            poly(c, [(X(pos(p) + i * h), Z(m + j * 2.5)) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))], LED_RED, None)
    poly(c, [(X(width[0]), Z(z0)), (X(width[1]), Z(z0)), (X(width[1]), Z(0)), (X(width[0]), Z(0))], PVC2, BLACK, .6)


def page_views(c):
    c.setPageSize((210 * mm, 297 * mm))
    text(c, 15, 281, "WIDE TIP: where the LEDs point", 16, bold=True)
    text(c, 15, 270, "From below, tip at the top (half size)", 11, bold=True)
    k = .5
    X = lambda x: 62 + x * k
    Y = lambda y: 184 + (y - 200) * k
    tail(c, X, Y, 200); lit(c, X, Y, k)
    text(c, X(0), Y(292), f"{FACING_BACK} face the back", 9, LED_RED, True, "c")
    for sg in (-1, 1):
        e = at(sg * LENGTH / 2)
        text(c, X(sg * 32), Y(262), f"{SIDE_EACH} face", 9, LED_RED, True, "c")
        text(c, X(sg * 32), Y(253), "left" if sg < 0 else "right", 9, LED_RED, True, "c")
    dim(c, X(-e[0]), Y(e[1]) - 9, X(e[0]), Y(e[1]) - 9, f"{2 * e[0]:.0f} between the ends", GREY)
    text(c, 120, 270, "From straight behind (half size)", 11, bold=True)
    flat_view(c, lambda x: 160 + x * k, lambda z: 259 + z * k, lambda p: p[0],
              (-width_at(240) / 2, width_at(240) / 2), lambda p: p[3])
    text(c, 120, 241, f"The {FACING_BACK} back LEDs show fully. The side ones", 9)
    text(c, 120, 236.5, "show only as thin slivers.", 9)
    text(c, 120, 224, "From the right side (half size)", 11, bold=True)
    flat_view(c, lambda y: 125 + (T.BODY_LENGTH - y) * k, lambda z: 213 + z * k, lambda p: p[1],
              (220, T.BODY_LENGTH), lambda p: p[2])
    text(c, 120, 195, f"The {SIDE_EACH} side LEDs and the curve show. The tip", 9)
    text(c, 120, 190.5, "is on the left here. The left side is the mirror image.", 9)
    text(c, 15, 166, "Indicators", 11, bold=True)
    for y, t in ((160, "Turning: the amber runs from the centre of the tip, round the corner and along the side."),
                 (154, f"Turning while braking: with TURN_LEDS at 14, amber uses the 14 end LEDs on that side. About {14 - SIDE_EACH} of them face"),
                 (149, "straight back. The brake light keeps the 7 in the middle, plus the whole other side.")):
        text(c, 15, y, t, 9.5)

    # section through the middle of the tip, 2:1
    text(c, 15, 130, "Cut through the middle of the tip, twice full size", 12, bold=True)
    s = 2.0; ex, top = 128, 112                     # tail edge on the page, top of sheet
    X = lambda d: ex - d * s                        # d = distance in from the edge
    Z = lambda z: top + z * s
    box = lambda d0, d1, z0, z1, f: poly(c, [(X(d0), Z(z0)), (X(d1), Z(z0)), (X(d1), Z(z1)), (X(d0), Z(z1))], f)
    bot = -SHEET - RIB_H
    box(0, 42, -SHEET, 0, PVC2)
    lip = INSET + TAPE_BACK
    box(lip, lip + SHEET, bot, -SHEET, PVC2)
    box(lip - TUBE_D, lip, ZT1, ZT0, SILICONE)
    m = ZLED
    box(INSET - .5, INSET, m - STRIP_W / 2, m + STRIP_W / 2, (.2, .5, .3))
    box(INSET - 2.1, INSET - .5, m - 2.5, m + 2.5, LED_RED)
    for z in (ZT0, ZT1):                             # clip grooves in both edges
        c.setFillColorRGB(1, 1, 1); c.setStrokeColorRGB(0, 0, 0); c.setLineWidth(.5)
        g = c.beginPath(); g.moveTo(X(lip - 2.8) * mm, Z(z) * mm)
        d = -1 if z == ZT0 else 1
        g.lineTo(X(lip - 3.4) * mm, Z(z + .6 * d) * mm); g.lineTo(X(lip - 4) * mm, Z(z) * mm); c.drawPath(g, fill=1)
    # cable tie: through the hole above the profile and round under the lip
    loop = [(lip - TUBE_D - .7, ZT0 + 1.6), (lip + SHEET + .7, ZT0 + 1.6), (lip + SHEET + .7, bot - .7), (lip - TUBE_D - .7, bot - .7)]
    poly(c, [(X(d), Z(z)) for d, z in loop], None, TIE, 1.4)
    text(c, X(0) + 4, Z(-1.5) - 1, "tail edge", 9, GREY)
    note(c, X(30), Z(-1.5), 34, 100, "PVC tail", "r")
    note(c, X(lip + SHEET / 2), Z(-21), 62, 70, "upright PVC lip", "r")
    note(c, X(INSET - .3), Z(m - 4.5), 146, 76, f"LED tape, about {STRIP_W:g} wide")
    note(c, X(INSET - 1.3), Z(m), 146, 84, "LED, facing back")
    note(c, X(lip - TUBE_D + 1), Z(m + 6), 146, 92, f"silicone profile, {TUBE_W:g} x {TUBE_D:g}")
    note(c, X(lip - TUBE_D - .7), Z(ZT0 + 1.2), 146, 100, "cable tie, through a hole in the lip")
    dim(c, X(lip), Z(bot) - 6, X(0), Z(bot) - 6, "", GREY)
    text(c, X(lip / 2), Z(bot) - 11, f"{lip:g}", 9, GREY, True, "c")
    dim(c, X(27), Z(bot), X(27), Z(-SHEET), f"{RIB_H:g}", GREY, -1)
    y = 41
    for t in ("Ordinary glue does not hold silicone. Use cable ties, or the clips sold for this profile if they can be screwed to the lip.",
              "Before cutting, bend the profile round the cardboard shape by hand first. If it kinks or twists, the corners must be wider.",
              "Seal both ends of the profile and the wire exit with end caps and neutral-cure silicone sealant.",
              f"PVC thickness ({SHEET:g} mm) is a guess. Keep the last part of the tail flat where the light sits."):
        text(c, 15, y, t, 9.5); y -= 6
    c.showPage()


def page_full(c):
    """A4 landscape at full size: where to glue, and the strip to cut."""
    c.setPageSize((297 * mm, 210 * mm))
    X = lambda x: 148.5 + x
    Y = lambda y: 78 + (y - 225)
    tail(c, X, Y, 225); lit(c, X, Y)
    seg(c, X(0), Y(225), X(0), Y(T.BODY_LENGTH), GREY, .35, ([10, 3, 2, 3],))
    text(c, 12, 193, "WIDE TIP: light, full size", 14, bold=True)
    text(c, 12, 187, "Underside, tip at the top.", 9.5)
    text(c, 12, 182, "Print at 100% on A4 landscape.", 9.5)
    text(c, X(0), Y(287), "Upright PVC lip goes on the grey line", 11, bold=True, align="c")
    text(c, X(0), Y(281), "Profile on the outside, lit face out", 9.5, align="c")
    a = at(-LENGTH / 2)
    note(c, X(a[0]), Y(a[1]), X(-38), Y(252), "Data in (DIN)\nat this end: your left\nwhen riding")
    T.scale_bar(c, 185, 188)
    # strip pattern
    total, x0, y0 = LIP_LEN, 148.5 - LIP_LEN / 2, 38
    poly(c, [(x0, y0), (x0 + total, y0), (x0 + total, y0 + RIB_H), (x0, y0 + RIB_H)], PVC)
    y1 = y0 + RIB_H - TIE_ROOM                       # top of the profile; the tail is above
    for z in (y0 + 1, y1): seg(c, x0, z, x0 + total, z, LED_RED, .5, (3, 2))
    for s in TIES:
        x = 148.5 + lip_pos(s)
        for e in (-1.5, 1.5):
            c.setFillColorRGB(1, 1, 1); c.setStrokeColorRGB(0, 0, 0); c.setLineWidth(.6)
            c.circle((x + e) * mm, (y1 + 1.8) * mm, 1.0 * mm, fill=1)
    seg(c, 148.5, y0 - 2, 148.5, y0 + RIB_H + 2, GREY, .5)
    text(c, x0, y0 + RIB_H + 4, f"PVC lip to cut, laid flat: {total:.0f} x {RIB_H:g} mm. The silicone profile sits between the red dashed lines.", 10, bold=True)
    text(c, x0, y0 - 6, "Drill the 6 pairs of 2 mm holes and join each pair into a slot for the cable tie. The top edge glues to the tail.", 9)
    text(c, x0, y0 - 11, f"Cut the silicone profile {LENGTH + 2 * END:.0f} mm long: {LENGTH:.0f} mm for the {LEDS} LEDs, plus {END:g} mm at each end.", 9)
    text(c, x0, 22, f"Warm the lip gently outdoors and form the two corners round a jar about {2 * (CORNER_R - TAPE_BACK - SHEET):.0f} mm across. "
         "Fit the profile after it cools.", 9)
    text(c, x0, 17, "The shape comes from make_template.py, so reprint this page if the tail sizes change.", 9)
    c.showPage()


if __name__ == "__main__":
    gap = min(math.dist(p[:2], q) for p in line(-LENGTH / 2, LENGTH / 2) for q in T.OUTLINE)
    print(f"{LEDS} LEDs = {LENGTH:.1f} mm; ends at {at(LENGTH/2)[:2]}; nose y {at(0)[1]:.1f}; "
          f"tape to edge {gap:.1f}; facing back {FACING_BACK}; lip {LIP_LEN:.1f} x {RIB_H:g}")
    c = canvas.Canvas("led-light-fit-A4.pdf"); c.setTitle("Xpulse tail tidy: tail light fit")
    page_iso(c); page_views(c); page_full(c); c.save()
