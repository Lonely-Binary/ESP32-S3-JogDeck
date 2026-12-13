# -*- coding: utf-8 -*-
"""JogDeck case + desk stand. All parameters are at the top. Units: mm.
Run: freecadcmd build_case.py   (FreeCAD 1.x; writes case/stl/*.stl and case/step/*.step)
Frame: x 0 (USB end)..69.6 (wheel end), y 0..-25.4, z toward the ESP32-S3, screen at z<0."""
import os, math
import FreeCAD as A, Part, MeshPart

# ================= parameters =================
# product
PCB_L, PCB_W, PCB_T = 69.6, 25.4, 1.6
GLASS_Z   = -2.81      # screen glass face
S3_TOP_Z  = 16.88      # top of the USB shells (total thickness 19.69)
S3_PCB_Z  = 13.60      # outer face of the ESP32-S3 board
ACTIVE    = (3.84, 59.14, -20.10, -5.30)            # active display area x0 x1 y0 y1
WHEEL     = (-19.25, -5.39, 1.10, 4.05)             # part of the wheel outside the board y0 y1 z0 z1
USBS      = ((-11.64, -2.33, 13.60, 16.88), (-23.09, -13.99, 13.61, 16.78))
BUTTONS   = ((14.10, -7.24), (14.10, -18.80))       # BOOT, RESET
# clearances (on the loose side)
GAP       = 0.35       # board edge to inner wall, each side
GAP_GLASS = 0.50       # glass to front plate, glass is never pressed
GAP_BACK  = 0.60       # top of the ESP32-S3 to back plate
GAP_CLAMP = 0.15       # wheel-end posts to back of the screen board
GAP_S3    = 0.50       # USB-end rib to the ESP32-S3 board
GAP_WHEEL = 0.60       # around the wheel opening
GAP_USB   = 0.40       # around the USB openings
GAP_LIP   = 0.15       # tongue to front shell, each side
# wall thickness
PLATE     = 1.6        # front and back plates
W_SIDE    = 2.4        # long sides
W_USB     = 1.15       # USB end (thin, so the ports sit flush)
W_WHEEL   = 1.6        # wheel end (thin, so more wheel shows)
# shape
R_CORNER, CHAMFER = 3.0, 1.5
WIN_MARGIN, WIN_BEVEL = 0.40, 1.20                  # window margin around the display; 45 degree bevel
# folded seam (from the bed, multiples of the 0.2 layer height)
SEAM_LOW, SEAM_HIGH, SEAM_MID_X = 7.6, 20.2, 32.0
RAMP_GAP  = 0.15
BACK_AT_HIGH = 3.8     # back shell depth above the high seam; checked against GAP_BACK
# tongue and snap bumps
LIP_T, LIP_H = 0.9, 2.2
LIP_X     = (6.9, 62.6)
SNAP_OUT  = 0.40       # snap bump height; minus GAP_LIP = interference (0.25). Too tight: lower it, too loose: raise it
SNAP_L    = 10.0
SNAP_X    = (14.5, 53.0)
BTN_D     = 2.6
# test piece
TEST_X    = 42.0       # the test piece keeps only x above this
# desk stand
TILT      = 25.0       # screen lean back from vertical, degrees
ST_LEN    = 50.0       # stand length
ST_T      = 3.2        # stand wall
ST_FIT    = 0.8        # slot is this much wider than the case
ST_LIP    = 4.5        # front lip height (clear of the screen)
ST_BACK   = 23.0       # backrest height
# ========================================

HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.dirname(HERE)
V = A.Vector; E = 0.01
CX0, CX1, CY0, CY1 = -GAP, PCB_L+GAP, -PCB_W-GAP, GAP
OX0, OX1, OY0, OY1 = CX0-W_USB, CX1+W_WHEEL, CY0-W_SIDE, CY1+W_SIDE
ZF = GLASS_Z-GAP_GLASS-PLATE; CZ0 = ZF+PLATE
ZL, ZH = ZF+SEAM_LOW, ZF+SEAM_HIGH
ZB = ZH+BACK_AT_HIGH; CZ1 = ZB-PLATE
assert CZ1-S3_TOP_Z >= GAP_BACK-0.02, 'back shell too shallow: %.2f' % (CZ1-S3_TOP_Z)
YM = -PCB_W/2

def box(x0,x1,y0,y1,z0,z1): return Part.makeBox(x1-x0,y1-y0,z1-z0,V(x0,y0,z0))
def poly(pts): return Part.Face(Part.makePolygon(pts+pts[:1]))
def prism_x(yz,x0,x1): return poly([V(x0,y,z) for y,z in yz]).extrude(V(x1-x0,0,0))
def prism_y(xz,y0,y1): return poly([V(x,y0,z) for x,z in xz]).extrude(V(0,y1-y0,0))
def mirror_y(s): return s.mirror(V(0,YM,0),V(0,1,0))
def fuse(L): s=L[0]; return s.multiFuse(L[1:]).removeSplitter() if len(L)>1 else s
def octagon(y0,y1,z0,z1,c): return [(y0+c,z0),(y1-c,z0),(y1,z0+c),(y1,z1-c),(y1-c,z1),(y0+c,z1),(y0,z1-c),(y0,z0+c)]

def outer():
    b = box(OX0,OX1,OY0,OY1,ZF,ZB)
    b = b.makeFillet(R_CORNER,[e for e in b.Edges if abs(e.Vertexes[0].Z-e.Vertexes[1].Z)>1])
    return b.makeChamfer(CHAMFER,[e for e in b.Edges if all(abs(v.Z-ZF)<E for v in e.Vertexes) or all(abs(v.Z-ZB)<E for v in e.Vertexes)])

def window():
    x0,x1,y0,y1 = ACTIVE[0]-WIN_MARGIN,ACTIVE[1]+WIN_MARGIN,ACTIVE[2]-WIN_MARGIN,ACTIVE[3]+WIN_MARGIN
    r=lambda z,o: Part.makePolygon([V(x0-o,y0-o,z),V(x1+o,y0-o,z),V(x1+o,y1+o,z),V(x0-o,y1+o,z),V(x0-o,y0-o,z)])
    return Part.makeLoft([r(ZF,WIN_BEVEL),r(ZF+WIN_BEVEL,0)],True,True).fuse(box(x0,x1,y0,y1,ZF+WIN_BEVEL-E,CZ0+1))

def seam(dx=0.0, dz=0.0):
    h=(ZH-ZL)/2
    return [(200,ZL+dz),(SEAM_MID_X+h+dx,ZL+dz),(SEAM_MID_X-h+dx,ZH+dz),(-100,ZH+dz)]
def below(dx=0.0,dz=0.0): return prism_y([(-100,-60),(200,-60)]+seam(dx,dz),-80,60)

def openings():
    y0,y1,z0,z1=WHEEL; g=GAP_WHEEL
    L=[prism_x(octagon(y0-g,y1+g,z0-g,z1+g,1.0),PCB_L-1,OX1+1)]
    for (y0,y1,z0,z1) in USBS:
        g=GAP_USB; L.append(prism_x(octagon(y0-g,y1+g,z0-g,z1+g,0.8),OX0-1,1.0))
    return L

def snap(x,zc,grow=0.0):
    y=CY1+LIP_T; p=SNAP_OUT+grow; t=0.2; b=t+p
    return prism_x([(y-0.3,zc-b-0.0),(y,zc-b),(y+p,zc-t),(y+p,zc+t),(y,zc+b),(y-0.3,zc+b)],x-SNAP_L/2-grow,x+SNAP_L/2+grow)

def build():
    o=outer(); cav=box(CX0,CX1,CY0,CY1,CZ0,CZ1)
    op=openings()
    # ---- front shell ----
    f=o.common(below()).cut(cav).cut(window())
    xp=(6.3,63.2); yp=3.2
    posts=[]
    for xa,xb in ((CX0-0.3,xp[0]),(xp[1],CX1+0.3)):
        p=box(xa,xb,-yp,CY1+0.3,CZ0-0.3,0); posts+= [p,mirror_y(p)]
    f=fuse([f]+posts)
    lo=LIP_H+0.3
    rel=box(LIP_X[0]-0.15,LIP_X[1]+0.15,CY1-0.5,CY1+LIP_T+GAP_LIP,-60,60).cut(below(0,-lo))
    grooves=[snap(x,(ZH if x<SEAM_MID_X else ZL)-1.25,0.10) for x in SNAP_X]
    cut=[rel]+grooves; cut+= [mirror_y(c) for c in cut]
    # relief slot cuts the side wall only, not the front posts
    f=f.cut(Part.makeCompound(cut+op))
    # ---- back shell ----
    b=o.cut(below(RAMP_GAP)).cut(cav)
    lip=box(LIP_X[0],LIP_X[1],CY1,CY1+LIP_T,-60,60).common(below(RAMP_GAP,0.5)).cut(below(0,-LIP_H)).common(box(-50,200,-50,50,-50,CZ1+0.2))
    add=[lip]+[snap(x,(ZH if x<SEAM_MID_X else ZL)-1.25) for x in SNAP_X]
    s=0.15
    # wheel-end posts: hold the two corners of the screen board
    add+=[box(63.2,CX1-s,-yp,CY1-s,PCB_T+GAP_CLAMP,CZ1+0.3), box(63.2,CX1+0.3,-yp,CY1+0.3,ZL+0.2,CZ1+0.3)]
    # USB-end rib: locates the ESP32-S3 board edge
    add+=[box(CX0+s,6.3,-1.9,CY1-s,S3_PCB_Z+GAP_S3,CZ1+0.3), box(CX0-0.3,6.3,-1.9,CY1+0.3,ZH+0.2,CZ1+0.3)]
    add+= [mirror_y(a) for a in add]
    b=fuse([b]+add)
    holes=[]
    for x,y in BUTTONS:
        holes+=[Part.makeCylinder(BTN_D/2,10,V(x,y,CZ1-1)), Part.makeCone(BTN_D/2,BTN_D/2+0.6,0.6,V(x,y,ZB-0.6))]
    b=b.cut(Part.makeCompound(op+holes))
    return f.removeSplitter(), b.removeSplitter()

def stand_frame():
    """returns (P, t, n): case bottom-back corner, up along the screen, toward the viewer; u back, v up"""
    a=math.radians(TILT); return (0.0,ST_T+0.6),(math.sin(a),math.cos(a)),(-math.cos(a),math.sin(a))
def stand():
    P,t,n=stand_frame(); D=ZB-ZF+ST_FIT
    at=lambda a,b:(P[0]+a*t[0]+b*n[0],P[1]+a*t[1]+b*n[1])
    bt=at(ST_BACK,-ST_T); lf=at(ST_LIP,D+ST_T); q=at(-ST_T,D+ST_T)
    prof=[(q[0],0),q,lf,at(ST_LIP,D),at(0,D),at(0,0),at(ST_BACK,0),bt,(bt[0]+5.0,0)]
    face=poly([V(0,u,v) for u,v in prof]); solid=face.extrude(V(ST_LEN,0,0))
    # hollow inside to an even wall
    inner=[]
    ip=[(q[0]+ST_T,ST_T),at(-ST_T,D-0.6)]
    k=at(-ST_T,-ST_T)
    ucut=lambda v0,p,d: p[0]+d[0]*(v0-p[1])/d[1]
    # front triangle: under the cradle
    e1=at(-ST_T,D); u1=q[0]+ST_T
    v1=e1[1]+(u1-e1[0])*n[1]/n[0]; u2=e1[0]+(ST_T-e1[1])*n[0]/n[1]
    if v1>ST_T+2: inner.append([(u1,ST_T),(u1,v1),(u2,ST_T)])
    # rear triangle: behind the backrest
    b1=at(0,-ST_T); bfoot=(bt[0]+5.0,0); dx=bfoot[0]-bt[0]; L=math.hypot(dx,bt[1])
    off=lambda v: bt[0]+(bt[1]-v)*dx/bt[1]-ST_T*L/bt[1]
    ul=lambda v: b1[0]+(v-b1[1])*t[0]/t[1]
    vt=ST_T
    while ul(vt)+1.2<off(vt) and vt<bt[1]: vt+=0.05
    if vt>ST_T+3: inner.append([(ul(ST_T)+0.01,ST_T),(off(ST_T),ST_T),(off(vt),vt),(ul(vt),vt)])
    for pts in inner:
        c=poly([V(-1,u,v) for u,v in pts]).extrude(V(ST_LEN+2,0,0))
        ed=[e for e in c.Edges if abs(e.Vertexes[0].X-e.Vertexes[-1].X)>1]
        try: c=c.makeFillet(1.0,ed)
        except Exception: pass
        solid=solid.cut(c)
    key=[((q[0],0),1.0),(lf,1.2),(at(ST_LIP,D),1.2),(at(ST_BACK,0),1.2),(bt,1.2),((bt[0]+5,0),1.0),(q,2.0)]
    for (u,v),r in key:
        ed=[e for e in solid.Edges if len(e.Vertexes)==2 and abs(e.Vertexes[0].X-e.Vertexes[1].X)>1 and all(math.hypot(w.Y-u,w.Z-v)<0.02 for w in e.Vertexes)]
        if ed: solid=solid.makeFillet(r,ed)
    return solid.removeSplitter()
def case_on_stand():
    """transform from case frame to stand frame"""
    P,t,n=stand_frame(); x=(ST_LEN-(OX1-OX0))/2-OX0+0.0
    # case -y = screen up, -z = toward the viewer
    m=A.Matrix(1,0,0,0, 0,-t[0],-n[0],0, 0,-t[1],-n[1],0, 0,0,0,1)
    c=m.multVec(V(0,OY1,ZB)); m.A14=x; m.A24=P[0]-c.y; m.A34=P[1]-c.z
    return m

def place(s,kind):
    s=s.copy()
    if kind=='back': s.rotate(V(0,0,0),V(1,0,0),180)
    if kind=='stand': s.rotate(V(0,0,0),V(0,1,0),-90)
    b=s.BoundBox; s.translate(V(-b.XMin,-b.YMin,-b.ZMin)); return s
def export(s,name,kind):
    p=place(s,kind); assert p.isValid() and len(p.Solids)==1,(name,p.isValid(),len(p.Solids))
    p.exportStep('%s/step/jogdeck-%s.step'%(OUT,name))
    MeshPart.meshFromShape(Shape=p,LinearDeflection=0.02,AngularDeflection=0.15).write('%s/stl/jogdeck-%s.stl'%(OUT,name))
    b=p.BoundBox; print('%s  %.2f x %.2f x %.2f  %.2f cm3'%(name,b.XLength,b.YLength,b.ZLength,p.Volume/1000))

if __name__ in ('__main__','build_case') and not os.environ.get('JOGDECK_LIB'):
    f,b=build(); st=stand()
    export(f,'case-front','front'); export(b,'case-back','back'); export(st,'case-stand','stand')
    k=box(TEST_X,200,-80,60,-60,60)
    export(f.common(k),'case-test-front','front'); export(b.common(k),'case-test-back','back')
    Part.makeCompound([f,b]).exportStep(OUT+'/step/jogdeck-case-assembly.step')
    print('case outer %.2f x %.2f x %.2f'%(OX1-OX0,OY1-OY0,ZB-ZF))
