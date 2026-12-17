# -*- coding: utf-8 -*-
"""JogDeck radio: the shared front shell + a radio body (the standard back with a speaker and battery box
grown underneath, one piece) + a grille panel that snaps into the box.
  - front shell: the shared one, unchanged.
  - body: prints back side down.
  - grille panel: 5 sound slots, a frame for a 30 x 20 x 7 mm speaker (with crush ribs) on the back, a snap tongue at each end.
    Prints face down.
Details:
  - TOP_GAP leaves room under the front shell's bottom wall, so it can flex out while the snaps click in.
  - A plug hole at the USB end, in the half next to the back plate, lets the two MX1.25 battery and speaker
    plugs through, one at a time. The front shell covers it.
  - A straight 45 deg lanyard hole at the wheel-end bottom corner, from the back face to the end face.
Uses build_case.py and build_case_family.py (same folder) as libraries.
Run: freecadcmd build_radio.py   -> stl/jogdeck-case-radio-*.stl and step/ (print orientation)
Frame: board coordinates (x 0 at the USB end .. 69.6 at the wheel end, screen faces -z, +y = bottom edge)."""
import os, sys, math
os.environ['JOGDECK_LIB']='1'; os.environ['JOGDECK_V2_LIB']='1'
H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,H)
import FreeCAD as A, Part
import build_case_family as T
C=T.C; V=A.Vector; poly=C.poly; box=C.box; prism_x=C.prism_x; prism_y=C.prism_y; fuse=C.fuse
OX0,OX1,OY0,OY1,ZF=C.OX0,C.OX1,C.OY0,C.OY1,C.ZF

# ================= parameters =================
WALL     = 2.4      # box end and bottom walls
BACKW    = 1.6      # box back wall (same as the back plate)
TOPF     = 1.0      # box top plate, under the front shell
TOP_GAP  = 1.0      # gap from the front shell's bottom edge to the box. The wall flexes out ~0.65 mm while snapping in
IN_H     = 25.0     # box inside height (speaker 20 + room)
PANEL_T  = 2.0      # grille panel thickness
FIT      = 0.15     # gap around the grille panel
LEDGE    = 0.8      # ledges above and below that stop the panel being pushed in (45 deg underneath)
SPK      = (30.0, 20.0, 7.0)   # speaker length x height x thickness (drawing: 30 x 20 x 7 +-0.2)
SPK_FIT  = 0.2      # speaker frame clearance per side
RIB      = 0.35     # 6 crush ribs inside the frame reach in this far, so a 29.8..30.2 mm speaker is held
RIB_W    = 1.2      # crush rib base width
RING_T, RING_H = 1.2, 4.0      # speaker frame wall and height
SLOT_W, SLOT_P, SLOT_M = 1.8, 3.6, 6.0   # sound slot width, pitch, distance from the ends
TONGUE   = (8.0, 1.8, 11.0)    # snap tongue width (y) x thickness (x) x length (z)
TONGUE_G = 2.0      # 45 deg fillet inside the tongue root, so the root is not a sharp corner
BUMP     = 0.5      # tongue bump, clicks into the window in the end wall. Too tight: lower, too loose: raise
WIN_BUMP = 0.6      # the end-wall windows are cut for this bump
BUMP_RET = 65.0     # angle of the bump's pull-out face
WIN_FIT  = 0.3      # window is this much wider than the tongue
WIRE_SKIN= 0.8      # back plate left under the plug hole
PLUG_HOLE= (0.9, 6.6)          # plug hole x range (5.7 wide): two MX1.25 2-pin plugs (about 4.3 x 3.2), one at a time
PLUG_LEN = 11.0                # plug hole length (z), measured from the back plate
PRY_W    = 10.0     # pry notch under the grille panel
# lanyard hole: wheel-end bottom corner, one straight 45 deg hole from the back face to the end face
LOOP_D   = 3.0      # hole diameter
LOOP_IN  = 4.5      # hole centre above the bottom face
LOOP_A   = 5.0      # where the centre line meets the back face (from the end) and the end face (from the back)
LOOP_BLK = 7.0      # solid block inside the box corner around the hole
# ==============================================

ZB,CZ1=T.depth(False)
Y_IN0=OY1+TOP_GAP+TOPF; Y_IN1=Y_IN0+IN_H; Y_BOT=Y_IN1+WALL
X_IN0=OX0+WALL; X_IN1=OX1-WALL
Z_IN1=ZB-BACKW
XC=(X_IN0+X_IN1)/2; YC=(Y_IN0+Y_IN1)/2

def big_outer():
    b=box(OX0,OX1,OY0,Y_BOT,ZF,ZB)
    b=b.makeFillet(C.R_CORNER,[e for e in b.Edges if abs(e.Vertexes[0].Z-e.Vertexes[1].Z)>1])
    return b.makeChamfer(C.CHAMFER,[e for e in b.Edges if all(abs(v.Z-ZF)<0.01 for v in e.Vertexes) or all(abs(v.Z-ZB)<0.01 for v in e.Vertexes)])

def tongue_pts(p=None):
    """tongue + bump (x>0 faces out), in the xz plane; origin = outer face of the tongue at the panel back"""
    w,t,L=TONGUE; p=BUMP if p is None else p; zt=L-0.8                 # bump tip zt from the root
    zr=zt-0.2-p/math.tan(math.radians(BUMP_RET)); zl=zt+0.2+p       # pull-out face / 45 deg lead-in face
    return [(-t,0),(0,0),(0,zr),(p,zt-0.2),(p,zt+0.2),(0,min(zl,L)),(0,L),(-t,L)], (zr,zl)

def lanyard():
    """returns (solid corner block, hole). The body prints back side down, so the hole is at 45 deg to the bed"""
    k=LOOP_BLK; blk=box(X_IN1-k+WALL,X_IN1+0.01,Y_IN1-k+WALL,Y_IN1+0.01,ZB-k,Z_IN1+0.01)
    yh=Y_BOT-LOOP_IN; r=LOOP_D/2; a=LOOP_A; L=a*math.sqrt(2)
    d=V(1,0,-1).normalize(); p0=V(OX1-a,yh,ZB)-d*3.0
    return blk, Part.makeCylinder(r,L+6.0,p0,d)

def build_body():
    B=T.build_back(False)
    fill=big_outer().cut(T.outer(ZB))
    # the front shell comes off straight forward: nothing in its footprint (y < box top)
    fill=fill.cut(box(OX0-1,OX1+1,OY0-10,OY1+TOP_GAP,-60,60).common(C.below(C.RAMP_GAP)))
    body=B.fuse(fill).removeSplitter()
    cut=[]
    # box inside + open front
    cut.append(box(X_IN0,X_IN1,Y_IN0,Y_IN1,ZF-1,Z_IN1))
    # plug hole, USB-end corner, the half next to the back plate, cut clean through (no thin strips)
    z0=ZB-WIRE_SKIN-PLUG_LEN; z1=ZB-WIRE_SKIN
    cut.append(box(PLUG_HOLE[0],PLUG_HOLE[1],OY1-0.01,Y_IN0+0.5,z0,z1))                 # box top plate
    cut.append(box(PLUG_HOLE[0],PLUG_HOLE[1],C.CY1-0.1,OY1+0.01,C.ZH-1.0,z1))           # back's bottom wall (misses the board rib)
    # end-wall windows for the tongue bumps (also used to push the tongues in)
    w,t,L=TONGUE; _,(zr,zl)=tongue_pts(WIN_BUMP); zp=ZF+PANEL_T
    for xw,sg in ((X_IN0,-1),(X_IN1,1)):
        cut.append(box(min(xw,xw+sg*(WALL+1)),max(xw,xw+sg*(WALL+1)),YC-(w+WIN_FIT)/2,YC+(w+WIN_FIT)/2,zp+zr-0.1,zp+zl+0.1))
    # pry notch under the grille panel
    cut.append(box(XC-PRY_W/2,XC+PRY_W/2,Y_IN1-0.1,Y_IN1+0.8,ZF-1,ZF+1.2))
    body=body.cut(Part.makeCompound(cut))
    # ledges behind the grille panel, 45 deg underneath
    zl0=ZF+PANEL_T; L0=[]
    for ye,sg in ((Y_IN0,1),(Y_IN1,-1)):
        L0.append(prism_x([(ye,zl0),(ye+sg*LEDGE,zl0),(ye+sg*LEDGE,zl0+0.01),(ye,zl0+LEDGE+0.01)],X_IN0-0.01,X_IN1+0.01))
    blk,hole=lanyard(); L0.append(blk)
    body=body.fuse(L0).removeSplitter()
    body=body.cut(hole).removeSplitter()
    # the front shell's top-edge pry notch (the box covers the bottom one)
    return body.cut(T.pry(-1)).removeSplitter()

def build_panel():
    x0,x1=X_IN0+FIT,X_IN1-FIT; y0,y1=Y_IN0+FIT,Y_IN1-FIT; z0=ZF; z1=ZF+PANEL_T
    p=box(x0,x1,y0,y1,z0,z1)
    n=int((y1-y0-4)//SLOT_P); s=[]
    for i in range(n):                                       # sound slots, round ends
        yy=YC+(i-(n-1)/2)*SLOT_P
        c=box(x0+SLOT_M+SLOT_W/2,x1-SLOT_M-SLOT_W/2,yy-SLOT_W/2,yy+SLOT_W/2,z0-1,z1+1)
        for xx in (x0+SLOT_M+SLOT_W/2,x1-SLOT_M-SLOT_W/2): c=c.fuse(Part.makeCylinder(SLOT_W/2,PANEL_T+2,V(xx,yy,z0-1)))
        s.append(c)
    p=p.cut(Part.makeCompound(s))
    a=SPK[0]/2+SPK_FIT; b=SPK[1]/2+SPK_FIT; r=RING_T        # speaker frame
    ring=box(XC-a-r,XC+a+r,YC-b-r,YC+b+r,z1-0.01,z1+RING_H).cut(box(XC-a,XC+a,YC-b,YC+b,z1-1,z1+RING_H+1))
    h=RING_H; w=RIB_W/2; ribs=[]                            # crush ribs: 4 on the long sides, 2 on the ends
    for xx in (XC-8.0,XC+8.0):
        for yw,sg in ((YC-b,1),(YC+b,-1)):
            ribs.append(poly([V(xx-w,yw,z1),V(xx+w,yw,z1),V(xx,yw+sg*RIB,z1)]).extrude(V(0,0,h)))
    for xw,sg in ((XC-a,1),(XC+a,-1)):
        ribs.append(poly([V(xw,YC-w,z1),V(xw,YC+w,z1),V(xw+sg*RIB,YC,z1)]).extrude(V(0,0,h)))
    ring=ring.fuse(ribs)
    w,t,L=TONGUE; pts,_=tongue_pts(); add=[ring]
    for xe,sg in ((x0,-1),(x1,1)):                          # tongues + root fillets
        add.append(prism_y([(xe+sg*px,z1-0.01+pz) for px,pz in pts],YC-w/2,YC+w/2))
        g=TONGUE_G; add.append(prism_y([(xe+sg*px,z1-0.01+pz) for px,pz in ((-t+0.01,0),(-t-g,0),(-t+0.01,g+0.01))],YC-w/2,YC+w/2))
    return fuse([p]+add)

if __name__ in ('__main__','build_radio') and not os.environ.get('JOGDECK_RADIO_LIB'):
    T.write(T.onbed(build_body(),'back'),'radio-body')
    T.write(T.onbed(build_panel(),'front'),'radio-panel')
    print('outer %.1f x %.1f x %.1f mm (w x h x d)'%(OX1-OX0,Y_BOT-OY0,ZB-ZF))
