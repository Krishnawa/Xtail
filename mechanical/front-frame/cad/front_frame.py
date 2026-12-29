"""Steel front frame for the Hero Xpulse 200 4V: 3D model and flat cutting files (all sizes in mm).

Change a size below and run:  python3 front_frame.py
Needs: pip install cadquery ezdxf
Writes front-frame.step, front-frame.stl and one DXF for each flat part in dxf/.

Axes: x = across the bike (0 = centre line, + = the left side of the bike), f = forward from the fork, z = up.
The part numbers are the ones used in the PDF plan.
"""
import math
import os

import cadquery as cq
import ezdxf

HERE = os.path.dirname(os.path.abspath(__file__))
os.makedirs(os.path.join(HERE, "dxf"), exist_ok=True)

TUBE, WALL = 16.0, 1.6        # square tube. 15 x 15 also works, see the README
WIDTH = 190.0                 # outside to outside of the two tubes
TUBE_LENGTH = 371.0           # finished length. The plan cuts 372 and files it flat
BAR = 25.0                    # width of every flat bar
BOTTOM = 41.0                 # height of the tube bottom above the model origin
FRONT, BACK = 40.2, 24.2      # front and back face of the tubes
LOWER, UPPER = (3.373, 85.893), (-28.406, 148.264)   # fork holes, (f, z)
SLOT_ANGLE = 27.0             # the slots follow the fork, 27 degrees from upright

H = WIDTH / 2


# ---------------------------------------------------------------- helpers
def box(x0, x1, f0, f1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, f1 - f0, z1 - z0, centered=False).translate((x0, -f1, z0))


def rod(d, length, axis, at):
    turn = {"x": ((0, 1, 0), 90), "y": ((1, 0, 0), 90)}[axis]
    return cq.Workplane("XY").circle(d / 2).extrude(length / 2, both=True).rotate((0, 0, 0), *turn).translate(at)


def side(pts, x0, x1):
    """Extrude an outline drawn from the side, (f, z), between two x positions."""
    return cq.Workplane("YZ").polyline([(-f, z) for f, z in pts]).close().extrude(x1 - x0).translate((x0, 0, 0))


def slot(p, x):
    """7 x 11 slot through a strap, along the fork."""
    return (cq.Workplane("YZ").slot2D(11, 7, 90).extrude(20, both=True)
            .rotate((0, 0, 0), (1, 0, 0), -SLOT_ANGLE).translate((x, -p[0], p[1])))


# ---------------------------------------------------------------- 3D parts
parts = {}


def add(name, solid, pair=True):
    if pair:
        parts[name + "_L"] = solid
        parts[name + "_R"] = solid.mirror("YZ")
    else:
        parts[name] = solid


# 1 long tubes, with the 5.5 hole for the windshield rod at 247 from the bottom
tube = box(H - TUBE, H, BACK, FRONT, BOTTOM, BOTTOM + TUBE_LENGTH)
tube = tube.cut(box(H - TUBE + WALL, H - WALL, BACK + WALL, FRONT - WALL, 0, 500))
add("1_tube", tube.cut(rod(5.5, 80, "y", (H - TUBE / 2, -32, BOTTOM + 247))))


# 2 and 3 cross bars. z is the middle of the bar
def bar(f, z, t):
    return box(-H, H, f, f + t, z - BAR / 2, z + BAR / 2)


add("3_small_lamp_bar", bar(41, 53, 3), False)
add("2_headlight_bar", bar(41, 115.5, 5), False)
add("2_meter_bar", bar(18.4, 315, 5).cut(box(-22, 22, 0, 60, 290, 315)), False)
add("2_gps_bar", bar(18.4, 399.5, 5).cut(rod(10.5, 80, "y", (0, -20, 399.5))), False)

# 4 lower fork straps, two layers of 5 mm. 5 upper fork straps
low = [(-7, 73.5), (42, 73.5), (42, 98.5), (-1, 98.5), (-7, 90)]
add("4_lower_strap_inner", side(low, H, H + 5).cut(slot(LOWER, H + 5)))
add("4_lower_strap_outer", side(low, H + 5, H + 10).cut(slot(LOWER, H + 5)))
add("5_upper_strap", box(H, H + 5, -42, 40, 136, 161).cut(slot(UPPER, H)).cut(rod(10.5, 40, "x", (H, -8, 148.5))))

# 7 headlight tabs, 50 apart. 8 small lamp tabs, 37 apart in each pair
head = side([(46, 103), (86, 103), (86, 128), (76, 128), (46, 118)], 25, 30)
add("7_headlight_tab", head.cut(rod(8.5, 40, "x", (27, -76, 119))))
for name, x in (("8_lamp_tab_inner", 23), ("8_lamp_tab_outer", 63)):
    add(name, box(x, x + 3, 44, 89, 40.5, 65.5).cut(rod(6.5, 40, "x", (x, -79, 53))))

# 6 meter tabs, 45 degrees down towards the rider, holes 90 apart
k = math.sqrt(0.5)
Q = (-2.5, 300.3)


def tilt(s, t):
    return Q[0] + k * s - k * t, Q[1] + k * s + k * t


s1 = (18.4 - Q[0]) / k
mid = tilt(0, -1)
hole = (cq.Workplane("XY").circle(3.25).extrude(30, both=True)
        .rotate((0, 0, 0), (1, 0, 0), -45).translate((45, -mid[0], mid[1])))
add("6_meter_tab", side([tilt(-13, -3.5), tilt(s1 - 3.5, -3.5), tilt(s1 + 1.5, 1.5), tilt(-13, 1.5)], 32.5, 57.5).cut(hole))

# 9 windshield arms and 10 windshield plates. The plate lies on the windshield
n = cq.Vector(0.62905, -0.77608, 0.04463).normalized()   # out of the plate
along = cq.Vector(0.51181, 0.37026, -0.77522)            # along the plate
c = cq.Vector(84.36285, -120.90399, 90.36611)            # middle of its front face
arm = box(H - TUBE, H, FRONT + .4, 136, 79, 95).cut(box(H - TUBE + WALL, H - WALL, 30, 150, 79 + WALL, 95 - WALL))
add("9_windshield_arm", arm.cut(cq.Workplane(cq.Plane(c - n * 3, along, n)).rect(400, 400).extrude(200)))
add("10_windshield_plate", cq.Workplane(cq.Plane(c - n * 3, along, n)).rect(66, BAR).extrude(3)
    .cut(cq.Workplane(cq.Plane(c - n * 3, along, n)).pushPoints([(-23.5, 0), (23.5, 0)]).circle(3.5).extrude(20, both=True)))


# ---------------------------------------------------------------- flat parts
def flat(name, pts, holes=(), slots=()):
    """One DXF. holes: (x, y, diameter). slots: (x, y), 7 x 11, following the fork."""
    doc = ezdxf.new("R2010", setup=True)
    doc.units = ezdxf.units.MM
    m = doc.modelspace()
    m.add_lwpolyline(pts, close=True)
    for x, y, d in holes:
        m.add_circle((x, y), d / 2)
    for x, y in slots:
        a = math.radians(SLOT_ANGLE)
        u, v = (-math.sin(a), math.cos(a)), (math.cos(a), math.sin(a))
        p = [(x + i * 2 * u[0] + j * 3.5 * v[0], y + i * 2 * u[1] + j * 3.5 * v[1]) for i, j in ((-1, -1), (-1, 1), (1, 1), (1, -1))]
        m.add_lwpolyline([(*p[0], 1), (*p[1], 0), (*p[2], 1), (*p[3], 0)], format="xyb", close=True)
    doc.saveas(os.path.join(HERE, "dxf", name + ".dxf"))


def rect(w):
    return [(0, 0), (w, 0), (w, BAR), (0, BAR)]


FLAT = {
    "2-gps-bar_5mm_make-1": (rect(190), [(95, 12.5, 10.5)]),
    "2-meter-bar_5mm_make-1": ([(0, 0), (73, 0), (73, 12.5), (117, 12.5), (117, 0), (190, 0), (190, 25), (0, 25)],),
    "2-headlight-bar_5mm_make-1": (rect(190),),
    "3-small-lamp-bar_3mm_make-1": (rect(190),),
    "4-lower-fork-strap_5mm_make-4": ([(0, 0), (49, 0), (49, 25), (6, 25), (0, 16.5)], [], [(10.373, 12.393)]),
    "5-upper-fork-strap_5mm_make-2": (rect(82), [(50, 12.5, 10.5)], [(13.594, 12.264)]),
    "6-meter-tab_5mm_make-2": (rect(43), [(13, 12.5, 6.5)]),
    "7-headlight-tab_5mm_make-2": ([(0, 0), (40, 0), (40, 25), (30, 25), (0, 15)], [(30, 16, 8.5)]),
    "8-small-lamp-tab_3mm_make-4": (rect(45), [(35, 12.5, 6.5)]),
    "10-windshield-plate_3mm_make-2": (rect(66), [(9.5, 12.5, 7), (56.5, 12.5, 7)]),
}

if __name__ == "__main__":
    for name, args in FLAT.items():
        flat(name, *args)
    colours = {"1": "orange", "2": "steelblue", "3": "steelblue", "4": "gold", "5": "gold",
               "6": "mediumseagreen", "7": "mediumseagreen", "8": "mediumseagreen", "9": "mediumturquoise", "10": "mediumturquoise"}
    frame, mass = cq.Assembly(name="xpulse-front-frame"), 0
    for name, solid in parts.items():
        frame.add(solid, name=name, color=cq.Color(colours[name.split("_")[0]]))
        grams = solid.val().Volume() * 7.85e-3
        mass += grams
        print(f"{name:28s}{grams:7.0f} g")
    print(f"{'total':28s}{mass:7.0f} g, without welds and bolts")
    frame.export(os.path.join(HERE, "front-frame.step"))
    cq.exporters.export(cq.Workplane(obj=cq.Compound.makeCompound([s.val() for s in parts.values()])),
                        os.path.join(HERE, "front-frame.stl"), tolerance=0.05, angularTolerance=0.2)
