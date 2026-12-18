# -*- coding: utf-8 -*-
"""JogDeck flat radio: the same radio outside (73 x 60.3 x 24 mm), split front-to-back into two halves so that
every part is under 15 mm tall lying flat (it ships in a flat box, board not fitted).
  - front half: screen frame + the front of the speaker box. Prints screen side down.
  - back half:  back plate + walls + the rest of the box. Prints back side down.
  - grille panel: the same part as the radio (build_radio.build_panel), whole: the screw bosses sit behind it.
Inside the back half: (1) <- USB at the USB end, (2) at the wheel end, and the Lonely Binary logo on the box
section, read from lonely-binary-lockup.svg (the brand file, not redrawn) and engraved 0.4 mm.
The split is at Z_S. The wheel sits in the front half, the USB ports in the back half.
Fitting: hook the back half's full USB openings over the two USB ports first (step 1 inside the back half),
then swing it down about the USB-end bottom edge and press the wheel end down (step 2). Two M2 x 12 socket head
screws go in from the back into M2 x 4 x 3.5 heat-set brass inserts in the front half: the halves are held by
the screws, the snaps only line them up, so the case opens again and again without a pry tool.
  - Two screw bosses at the bottom corners of the box. In the front half they stop 0.2 mm behind the grille
    panel with a 45 deg underside on the bottom wall: the front face stays flat and nothing overhangs.
  - Top long wall: one lip + 4 snaps; bottom long wall: one lip between the screws + 2 snaps (0.5 / 50 deg,
    small on purpose: PLA, and the screws do the holding). No pry notch.
  - Wheel end: two solid 1.6 mm blocks in the corners (no snap, no flexing) keep the end walls from opening.
  - Two locating pins in the divider (back half) go into slotted holes in the front half.
  - A wire channel across the split at the USB end of the divider: lay the speaker and battery wires in it
    before closing.
Uses build_case.py, build_case_family.py and build_radio.py (same folder) as libraries.
Run: freecadcmd build_radio_flat.py   -> stl/jogdeck-case-radio-flat-front/back.stl and step/
Frame: board coordinates (x 0 at the USB end .. 69.6 at the wheel end, screen faces -z, +y = bottom edge)."""
import os, sys, math, re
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
SNAP_OUT, SNAP_RET = 0.5, 50.0   # snap bump and pull-out face angle: small, the screws hold the halves
LIP_TOP  = (7.0, 61.0)      # top-wall lip x range
LIP_BOT  = (15.0, 55.0)     # bottom-wall lip x range (between the two screws)
SNAPS    = ((12.0,9.0),(26.5,9.0),(41.0,9.0),(55.0,9.0))   # (centre x, length) on the top wall
SNAPS_BOT= ((24.0,9.0),(46.0,9.0))                         # on the bottom wall
PIV_X    = 0.6      # extra room at the wheel end of each lip slot (the back swings in)
END_TONG = ((-25.6,-22.1),(-3.3,0.2))   # wheel-end blocks, y ranges: corners only (the S3 board edge is in the middle)
END_T, END_L = 1.6, 2.2                 # wheel-end block thickness (x) and reach below the split
PINS     = (20.0, 50.0)   # locating pin x positions (in the divider)
PIN_D, PIN_L = 2.6, 2.5
PIN_FIT  = 0.15           # pin hole clearance per side in y; 0.6 more in x
PRY      = None             # top-wall pry notch (x0, x1, depth, height); none: the screws open it
WIRE_CH  = (0.9, 6.6, 3.0)  # wire channel x0 x1 and height (across the split)
PAD_GAP  = 0.3      # wheel-end pads above the S3 shield can
# screws: M2 x 12 socket head cap screw (head 3.6 x 1.8, 1.5 mm hex key) + M2 x 4 x 3.5 heat-set brass insert
SCREW_L  = 12.0               # screw length under the head: the tip ends 0.1 below the insert, all 4 mm engaged
SCREW_X  = (R.XC-26.0, R.XC+26.0)   # bottom corners of the box
SCREW_Y  = 28.0               # boss centre y (merged into the bottom wall)
BOSS_D   = 6.2                # boss diameter
BOSS_GAP = 0.2                # lowest point of the boss behind the grille panel
INS_D, INS_L = 3.2, 5.0       # insert hole diameter and depth (insert 4 + 1)
TIP_D, TIP_L = 2.2, 3.0       # hole under the insert for the screw tip
CLR_D    = 2.4                # clearance hole in the back half
HEAD_D, HEAD_H = 4.4, 2.0     # counterbore in the back: the head sits 0.2 below the surface
BAT_T    = 13.0               # largest battery thickness behind the 7 mm speaker
# marks inside the back half
MARK_H   = 0.4                # engraving depth (back plate 1.6)
LOGO_SVG = os.path.join(H,'lonely-binary-lockup.svg')
LOGO_W   = 60.0               # logo width (height follows, 579:100)
LOGO_C   = (R.XC, 15.5)       # logo centre, on the box section between the screw bosses
FONT     = '/System/Library/Fonts/Supplemental/Arial Bold.ttf'   # for the step numbers and "USB"
STEP_Y   = -12.7              # board section centre line
STEP1_X, STEP2_X = 6.0, 65.6  # (1) at the USB end, (2) at the wheel end
RING_R, RING_W = 3.4, 0.7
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
    dz=min(1.25,LIP_H-(0.2+SNAP_OUT)-0.05)
    return [snap(yf,sg,x,l,Z_S-dz,grow) for (_,_,sg,yf,_),SN in zip(LIPS,(SNAPS,SNAPS_BOT)) for x,l in SN]

def bosses():
    """screw bosses from the back plate to just behind the grille panel; 45 deg underside resting on the bottom wall"""
    zb=ZF+R.PANEL_T+BOSS_GAP; yw=R.Y_IN1; L=[]
    for x in SCREW_X:
        c=Part.makeCylinder(BOSS_D/2,ZB-ZF,V(x,SCREW_Y,ZF))
        L.append(c.cut(prism_x([(yw+3.0,zb-3.0),(yw-12.0,zb+12.0),(yw-12.0,ZF-1),(yw+3.0,ZF-1)],x-BOSS_D,x+BOSS_D)))
    return L
def screw_front():
    """front half: insert hole down from the split, a hole for the screw tip, a lead-in chamfer"""
    L=[]
    for x in SCREW_X:
        L.append(Part.makeCylinder(INS_D/2,INS_L+0.01,V(x,SCREW_Y,Z_S-INS_L)))
        L.append(Part.makeCylinder(TIP_D/2,TIP_L+0.01,V(x,SCREW_Y,Z_S-INS_L-TIP_L)))
        L.append(Part.makeCone(INS_D/2+0.4,INS_D/2,0.4,V(x,SCREW_Y,Z_S-0.4)))
    return L
def screw_back():
    """back half: clearance hole + counterbore with a 45 deg floor (prints back side down without overhang)"""
    L=[]; r0,r1=CLR_D/2,HEAD_D/2
    for x in SCREW_X:
        L.append(Part.makeCylinder(r0,ZB-Z_S+1,V(x,SCREW_Y,Z_S-0.5)))
        L.append(Part.makeCylinder(r1,HEAD_H+1,V(x,SCREW_Y,ZB-HEAD_H)))
        L.append(Part.makeCone(r0,r1,r1-r0,V(x,SCREW_Y,ZB-HEAD_H-(r1-r0))))
    return L

# ---------- marks: SVG outline -> faces (the logo uses absolute M L H V C Z only) ----------
def svg_loops(d,k,ox,oy,n=10):
    tok=re.findall(r'[MLHVCZ]|-?\d*\.?\d+(?:e-?\d+)?',d); i=0; cmd=None; loops=[]; cur=[]; p=(0.0,0.0)
    def num():
        nonlocal i; v=float(tok[i]); i+=1; return v
    while i<len(tok):
        t=tok[i]
        if t in 'MLHVCZ': cmd=t; i+=1
        if cmd=='M':
            if len(cur)>2: loops.append(cur)
            p=(num(),num()); cur=[p]; cmd='L'
        elif cmd=='L': p=(num(),num()); cur.append(p)
        elif cmd=='H': p=(num(),p[1]); cur.append(p)
        elif cmd=='V': p=(p[0],num()); cur.append(p)
        elif cmd=='C':
            a=p; b=(num(),num()); c=(num(),num()); e=(num(),num())
            for j in range(1,n+1):
                u=j/n; w=1-u
                cur.append((w**3*a[0]+3*w*w*u*b[0]+3*w*u*u*c[0]+u**3*e[0], w**3*a[1]+3*w*w*u*b[1]+3*w*u*u*c[1]+u**3*e[1]))
            p=e
        elif cmd=='Z':
            if len(cur)>2: loops.append(cur)
            cur=[]; cmd=None
    if len(cur)>2: loops.append(cur)
    out=[]
    for lp in loops:
        q=[]
        for u,v in lp:
            P=(ox+u*k, oy+v*k)        # SVG y down = board +y: reads right looking in from the open back half
            if not q or math.hypot(P[0]-q[-1][0],P[1]-q[-1][1])>1e-3: q.append(P)
        if math.hypot(q[0][0]-q[-1][0],q[0][1]-q[-1][1])<1e-3: q.pop()
        if len(q)>2: out.append(q)
    return out
def loops_face(loops,z):
    return Part.makeFace([Part.makePolygon([V(x,y,z) for x,y in lp]+[V(lp[0][0],lp[0][1],z)]) for lp in loops],'Part::FaceMakerBullseye')
def logo(z):
    """the brand lockup: the LB square engraved with the letters left standing, the wordmark engraved"""
    s=open(LOGO_SVG).read()
    W,Hh=[float(v) for v in re.search(r'viewBox="0 0 ([\d.]+) ([\d.]+)"',s).groups()]
    k=LOGO_W/W; ox=LOGO_C[0]-LOGO_W/2; oy=LOGO_C[1]-Hh*k/2
    g=float(re.search(r'scale\(([\d.]+)\)',s).group(1))
    rw=float(re.search(r'<rect width="([\d.]+)"',s).group(1)); rx=float(re.search(r'rx="([\d.]+)"',s).group(1))
    ds=re.findall(r' d="([^"]*)"',s)
    a=rw*g*k; r=rx*g*k; pts=[]
    for cx,cy,a0 in ((a-r,r,-90),(a-r,a-r,0),(r,a-r,90),(r,r,180)):
        for j in range(9):
            t=math.radians(a0+j*90/8); pts.append((ox+cx+r*math.cos(t), oy+cy+r*math.sin(t)))
    return [loops_face([pts],z).cut(loops_face(svg_loops(ds[0],g*k,ox,oy),z)), loops_face(svg_loops(ds[1],k,ox,oy),z)]
def text_face(txt,size,cx,cy,z):
    t=Part.makeCompound([Part.makeFace(ch,'Part::FaceMakerBullseye') for ch in Part.makeWireString(txt,FONT,size,0)])
    m=A.Matrix(); m.scale(1,-1,1); t=t.transformGeometry(m)
    b=t.BoundBox; t.translate(V(cx-(b.XMin+b.XMax)/2, cy-(b.YMin+b.YMax)/2, z-b.ZMin)); return t
def ring_num(n,cx,cy,z):
    ring=Part.Face(Part.Wire(Part.makeCircle(RING_R,V(cx,cy,z)))).cut(Part.Face(Part.Wire(Part.makeCircle(RING_R-RING_W,V(cx,cy,z)))))
    return [ring, text_face(str(n),4.2,cx,cy,z)]
def marks():
    """inside the back half: (1) <- USB at the USB end, (2) at the wheel end, the logo on the box section"""
    z0=R.Z_IN1-0.01; y=STEP_Y; F=[]
    if os.path.exists(FONT):
        F+=ring_num(1,STEP1_X,y,z0)
        F.append(C.poly([V(12.0,y,z0),V(15.5,y-2.2,z0),V(15.5,y-0.8,z0),V(20.5,y-0.8,z0),V(20.5,y+0.8,z0),V(15.5,y+0.8,z0),V(15.5,y+2.2,z0)]))
        F.append(text_face('USB',3.6,27.5,y,z0))
        F+=ring_num(2,STEP2_X,y,z0)
    else:
        print('font not found, step marks left out:',FONT)
    F+=logo(z0)
    return [f.extrude(V(0,0,MARK_H+0.01)) for f in F]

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
    if PRY: x0,x1,d,hh=PRY; cut.append(box(x0,x1,C.OY0-1,C.OY0+d,Z_S-hh/2,Z_S+hh/2))            # top-wall pry notch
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
    return s.cut(Part.makeCompound(holes)).removeSplitter().fuse(bosses()).removeSplitter()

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
    F=s.common(fr).cut(Part.makeCompound(snaps(0.10)+sockets()+screw_front())).removeSplitter()
    B=s.common(br).fuse(snaps()+end_tongues()+pins()).removeSplitter()
    B=B.cut(Part.makeCompound(screw_back()+marks())).removeSplitter()
    return F,B

if __name__ in ('__main__','build_radio_flat') and not os.environ.get('JOGDECK_FLAT_LIB'):
    F,B=build()
    F,B=T.onbed(F,'front'),T.onbed(B,'back')
    T.write(F,'radio-flat-front'); T.write(B,'radio-flat-back')
    print('lying flat: front half %.2f mm, back half %.2f mm tall (grille panel: build_radio.py)'%(F.BoundBox.ZLength,B.BoundBox.ZLength))