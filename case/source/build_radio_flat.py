# -*- coding: utf-8 -*-
"""JogDeck flat radio: the same radio outside (73 x 60.3 x 24 mm), split front-to-back into two halves so that
every part is under 15 mm tall lying flat (it ships in a flat box, board not fitted).
  - front half: screen frame + the front of the speaker box. Prints screen side down.
  - back half:  back plate + walls + the rest of the box. Prints back side down.
  - grille panel: the same part as the radio (build_radio.build_panel).
The split is at Z_S. The wheel sits in the front half, the USB ports in the back half.
Fitting: hook the back half's full USB openings over the two USB ports first, then swing it down about the
USB-end bottom edge and press the wheel end until it clicks.
  - Top and bottom long walls: one lip each + 4 snaps (0.8 / 65 deg, like the other backs).
  - Wheel end: two solid 1.6 mm blocks in the corners (no snap, no flexing) keep the end walls from opening.
  - Two locating pins in the divider (back half) go into slotted holes in the front half.
  - A wire channel across the split at the USB end of the divider: lay the speaker and battery wires in it
    before closing.
Uses build_case.py, build_case_family.py and build_radio.py (same folder) as libraries.
Run: freecadcmd build_radio_flat.py   -> stl/jogdeck-case-radio-flat-front/back.stl and step/
Frame: board coordinates (x 0 at the USB end .. 69.6 at the wheel end, screen faces -z, +y = bottom edge)."""
import os, sys, math
os.environ['JOGDECK_RADIO_LIB']='1'; os.environ['JOGDECK_V2_LIB']='1'; os.environ['JOGDECK_LIB']='1'
H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,H)
import FreeCAD as A, Part
import build_radio as R
T=R.T; C=T.C; V=A.Vector; box=C.box; prism_x=C.prism_x; fuse=C.fuse; mirror_y=C.mirror_y
ZF,ZB=R.ZF,R.ZB

# ================= parameters =================
MAX_H    = 14.8     # tallest part lying flat (box limit 15)
Z_S      = 9.2      # split height (board z). Front half ZF..Z_S, back half Z_S..ZB. The grille windows sit in the front half
GC       = 0.15     # clearance around the wheel filler block
LIP_T, LIP_H = C.LIP_T, 2.2
SNAP_OUT, SNAP_RET = T.SNAP_OUT, T.SNAP_RET
LIP_TOP  = (7.0, 61.0)      # top-wall lip x range (pry notch left free at the wheel end)
LIP_BOT  = (8.0, 62.0)      # bottom-wall lip x range
SNAPS    = ((12.0,9.0),(26.5,9.0),(41.0,9.0),(55.0,9.0))   # (centre x, length) on each long wall
PIV_X    = 0.6      # extra room at the wheel end of each lip slot (the back swings in)
END_TONG = ((-25.6,-22.1),(-3.3,0.2))   # wheel-end blocks, y ranges: corners only (the S3 board edge is in the middle)
END_T, END_L = 1.6, 2.2                 # wheel-end block thickness (x) and reach below the split
PINS     = (20.0, 50.0)   # locating pin x positions (in the divider)
PIN_D, PIN_L = 2.6, 2.5
PIN_FIT  = 0.15           # pin hole clearance per side in y; 0.6 more in x
PRY      = (62.0, 70.0, 0.8, 1.2)   # top-wall pry notch: x0 x1 depth height
WIRE_CH  = (0.9, 6.6, 3.0)  # wire channel x0 x1 and height (across the split)
PAD_GAP  = 0.3      # wheel-end pads above the S3 shield can
# ========================================
assert Z_S-LIP_H >= ZB-MAX_H-0.01, 'lip too low'

CX0,CX1,CY0,CY1,CZ0,CZ1=C.CX0,C.CX1,C.CY0,C.CY1,C.CZ0,ZB-C.PLATE
BIG=200.0
def snap(yf,sg,x,L,zc,grow=0.0):
    p=SNAP_OUT+grow; t=0.2; b=t+p; r=t+p/math.tan(math.radians(SNAP_RET))
    pts=[(yf-sg*0.3,zc-b),(yf,zc-b),(yf+sg*p,zc-t),(yf+sg*p,zc+t),(yf,zc+r),(yf-sg*0.3,zc+r)]
    return prism_x(pts,x-L/2-grow,x+L/2+grow)
# the two long-wall lips: (lip y0, y1, outward sign, outer face y, x range)
LIPS=((CY0-LIP_T,CY0,-1,CY0-LIP_T,LIP_TOP),(R.Y_IN1,R.Y_IN1+LIP_T,1,R.Y_IN1+LIP_T,LIP_BOT))
def snaps(grow=0.0):
    dz=min(1.25,LIP_H-(0.2+SNAP_OUT)-0.05); return [snap(yf,sg,x,l,Z_S-dz,grow) for _,_,sg,yf,_ in LIPS for x,l in SNAPS]

def solid():
    o=R.big_outer(); cut=[]
    cut.append(box(CX0,CX1,CY0,CY1,CZ0,CZ1))                       # board cavity
    cut.append(C.window()); cut+=C.openings()
    cut.append(box(R.X_IN0,R.X_IN1,R.Y_IN0,R.Y_IN1,ZF-1,R.Z_IN1))   # speaker / battery box
    a,b,h=WIRE_CH; cut.append(box(a,b,CY1-0.1,R.Y_IN0+0.1,Z_S-h/2,Z_S+h/2))   # wire channel across the split
    w,t,L=R.TONGUE; _,(zr,zl)=R.tongue_pts(R.WIN_BUMP); zp=ZF+R.PANEL_T
    for xw,sg in ((R.X_IN0,-1),(R.X_IN1,1)):
        cut.append(box(min(xw,xw+sg*(R.WALL+1)),max(xw,xw+sg*(R.WALL+1)),R.YC-(w+R.WIN_FIT)/2,R.YC+(w+R.WIN_FIT)/2,zp+zr-0.1,zp+zl+0.1))
    cut.append(box(R.XC-R.PRY_W/2,R.XC+R.PRY_W/2,R.Y_IN1-0.1,R.Y_IN1+0.8,ZF-1,ZF+1.2))   # grille panel pry notch
    x0,x1,d,hh=PRY; cut.append(box(x0,x1,C.OY0-1,C.OY0+d,Z_S-hh/2,Z_S+hh/2))            # top-wall pry notch
    s=o.cut(Part.makeCompound(cut))
    add=[]
    xp=(6.3,63.2); yp=3.2                                           # four posts that hold the screen board
    for xa,xb in ((CX0-0.3,xp[0]),(xp[1],CX1+0.3)):
        p=box(xa,xb,-yp,CY1+0.3,CZ0-0.3,0); add+=[p,mirror_y(p)]
    q=[box(CX0+0.15,6.3,-1.9,CY1-0.15,C.S3_PCB_Z+C.GAP_S3,CZ1+0.3),box(CX0-0.3,6.3,-1.9,CY1+0.3,C.ZH+0.2,CZ1+0.3)]
    add+=q+[mirror_y(a) for a in q]                                 # USB-end ribs over the S3 board
    for ya,yb in T.FIN_Y: add.append(box(57.0,61.0,ya,yb,T.MOD_TOP+PAD_GAP,CZ1+0.3))   # wheel-end pads above the shield can
    zl0=ZF+R.PANEL_T
    for ye,sg in ((R.Y_IN0,1),(R.Y_IN1,-1)):
        add.append(prism_x([(ye,zl0),(ye+sg*R.LEDGE,zl0),(ye+sg*R.LEDGE,zl0+0.01),(ye,zl0+R.LEDGE+0.01)],R.X_IN0-0.01,R.X_IN1+0.01))
    blk,hole=R.lanyard(); add.append(blk)
    s=s.fuse(add).removeSplitter()
    holes=[hole]
    for x,y in C.BUTTONS:
        holes+=[Part.makeCylinder(C.BTN_D/2,10,V(x,y,CZ1-1)),Part.makeCone(C.BTN_D/2,C.BTN_D/2+0.6,0.6,V(x,y,ZB-0.6))]
    return s.cut(Part.makeCompound(holes)).removeSplitter()

def regions():
    fr=box(-BIG,BIG,-BIG,BIG,-BIG,Z_S); br=box(-BIG,BIG,-BIG,BIG,Z_S,BIG)
    fadd=[]
    y0,y1,z0,z1=C.WHEEL; g=C.GAP_WHEEL                              # wheel: open to the split in the front half, filled from the back half
    fcut=[box(CX1-0.5,C.OX1+1,y0-g,y1+g,z1+g-1.0,Z_S+1)]
    badd=[box(CX1-0.5,C.OX1+1,y0-g+GC,y1+g-GC,z1+g,Z_S+0.01)]
    for ya,yb,sg,yf,(xa,xb) in LIPS:                                # lips reach down from the back half
        badd.append(box(xa,xb,ya,yb,Z_S-LIP_H,Z_S+0.01))
        yi=yb if sg<0 else ya                                       # inner face of the lip
        fcut.append(box(xa-0.15,xb+0.15+PIV_X,min(yi-sg*0.5,yf+sg*C.GAP_LIP),max(yi-sg*0.5,yf+sg*C.GAP_LIP),Z_S-LIP_H-0.3,Z_S+1))
    if fadd: fr=fr.fuse(fadd)
    fr=fr.cut(Part.makeCompound(fcut)); br=br.fuse(badd)
    return fr,br

def end_tongues():
    """solid 1.6 mm blocks in the wheel-end corners: no bump, no flexing; they stop the end walls opening"""
    xf=CX1-C.GAP_LIP; L=[]
    for ya,yb in END_TONG:
        L.append(box(xf-END_T,xf,ya,yb,Z_S-END_L,Z_S+0.01))
        x0=xf-END_T; x1=CX1+0.3
        L.append(C.poly([V(x0,ya,Z_S),V(x1,ya,Z_S),V(x1,ya,Z_S+(x1-x0)+0.3),V(x0,ya,Z_S+0.3)]).extrude(V(0,yb-ya,0)))   # 45 deg web to the end wall (no overhang printing back side down)
    return L
def pins():
    yc=(CY1+R.Y_IN0)/2; L=[]
    for x in PINS:
        c=Part.makeCylinder(PIN_D/2,PIN_L,V(x,yc,Z_S-PIN_L+0.01)); L.append(c.makeChamfer(0.5,[e for e in c.Edges if abs(e.Vertexes[0].Z-(Z_S-PIN_L+0.01))<0.01]))
    return L
def sockets():
    yc=(CY1+R.Y_IN0)/2; r=PIN_D/2+PIN_FIT; L=[]
    for x in PINS:
        L.append(Part.makeCylinder(r,PIN_L+0.5,V(x-0.3,yc,Z_S-PIN_L-0.5)).fuse(Part.makeCylinder(r,PIN_L+0.5,V(x+0.3,yc,Z_S-PIN_L-0.5))).fuse(box(x-0.3,x+0.3,yc-r,yc+r,Z_S-PIN_L-0.5,Z_S+0.1)))
    return L
def build():
    s=solid(); fr,br=regions()
    F=s.common(fr).cut(Part.makeCompound(snaps(0.10)+sockets())).removeSplitter()
    B=s.common(br).fuse(snaps()+end_tongues()+pins()).removeSplitter()
    return F,B

if __name__ in ('__main__','build_radio_flat'):
    F,B=build()
    F,B=T.onbed(F,'front'),T.onbed(B,'back')
    T.write(F,'radio-flat-front'); T.write(B,'radio-flat-back')
    print('lying flat: front half %.2f mm, back half %.2f mm tall (grille panel: build_radio.py)'%(F.BoundBox.ZLength,B.BoundBox.ZLength))