# The apron crew's radio headset (owner 12-02): one set of numbers for the blueprint (make_apronheadset_blueprint.py) and
# the Blender model (make_apronheadset.py). Metres. Axes: origin = midpoint between the two ear-cup centres, +z up,
# +y = the wearer's front, +x = the wearer's right (so the wearer's left is -x).
import math

INNER = 0.150          # inner span between the two cushions (adjustable: move the cups in x)
CUSH_T = 0.022         # cushion thickness (head side to the cup's base plate)
CUP_AY = 0.035         # cup half-size front-back (70 mm)
CUP_AZ = 0.0425        # cup half-size up-down (85 mm)
CUP_D = 0.045          # cup shell depth
CUP_P = 2.4            # superellipse exponent of the cup outline (a slightly squared oval)
DOME_N = 2.6           # superellipse exponent of the dome (rounded shoulder, flat-ish face)
LIP = 0.006            # straight lip of the shell before the dome starts
X_CUSH = INNER / 2                 # cushion face (the cup part's origin)
X_SHELL = X_CUSH + CUSH_T          # shell base
X_OUT = X_SHELL + CUP_D            # shell outer face
X_YOKE = X_SHELL + 0.013           # yoke pivot pins on the shell's front and back
BAND_TOP = 0.148                   # outer top of the headband above the cup centres (pad face about 130 mm up = an adult crown)
BAND_ZC = 0.092                    # band arch springs right above the sleeve tops (an elliptic arch 220 x 54 mm, round, no flat top)
BAND_W = 0.028                     # band width (front-back)
BAND_T = 0.0045                    # band thickness
BAND_B = BAND_TOP - BAND_ZC - BAND_T / 2
FORK_TOP = 0.056                   # yoke arch top (centre line) above the cup centre
SLEEVE_Z = (0.045, 0.091)          # yoke sleeve (height adjust) bottom/top: the band's straight legs slide in it
BAND_END = 0.066                   # bottom of the band's legs (inside the sleeves)
BAND_SLIDE = 0.020                 # the whole band slides +-20 mm along +z in the sleeves (head height fitting)
BOOM_SIDE = -1                     # boom on the wearer's left cup
HUB_YZ = (0.022, -0.016)           # boom hub on the left cup's dome (y front, z)
KNOB_YZ = (-0.014, -0.018)         # volume knob on the left cup's dome
PTT_YZ = (0.008, -0.010)           # push-to-talk on the right cup's dome
CABLE_YZ = (-0.008, -0.040)        # cable exit, underside of the left cup
# the boom's centre line (left side, x negative): hub -> along the cheek -> the mic at the left mouth corner
BOOM_PTS = [(-0.1400, 0.022, -0.016), (-0.1330, 0.058, -0.026), (-0.1060, 0.092, -0.046), (-0.0680, 0.114, -0.061),
            (-0.0420, 0.1205, -0.0685)]
MIC = (-0.0330, 0.1205, -0.0695)   # windscreen centre (about 20 mm in front of the left mouth corner)


def sgnpow(v, e): return math.copysign(abs(v) ** e, v)


def oval(th, ay=CUP_AY, az=CUP_AZ, p=CUP_P):
    """A point of the cup outline (y, z) at angle th."""
    return ay * sgnpow(math.cos(th), 2 / p), az * sgnpow(math.sin(th), 2 / p)


def shell_u(y, z):
    """The shell's height above its base (along the cup axis) over the point (y, z) of the cup."""
    s = (abs(y / CUP_AY) ** CUP_P + abs(z / CUP_AZ) ** CUP_P) ** (1 / CUP_P)
    if s >= 1: return 0.0
    return LIP + (CUP_D - LIP) * (1 - s ** DOME_N) ** (1 / DOME_N)


def band_pt(t):
    """The headband's centre line, t in [-pi/2, pi/2] (x, z)."""
    return (X_YOKE * math.sin(t), BAND_ZC + BAND_B * math.cos(t))


def boom_len():
    return sum(math.dist(a, b) for a, b in zip(BOOM_PTS, BOOM_PTS[1:])) + math.dist(BOOM_PTS[-1], MIC)
