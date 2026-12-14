# -*- coding: utf-8 -*-
"""JogDeck case family: one front shell for every version, only the back changes.
  standard two-piece = front + back + stand       standard wedge = front + back with wedge foot
  large two-piece    = front + large back + stand  large wedge    = front + large back with wedge foot
Details:
  - 3 snaps per side; a pry notch at the wheel end (bottom edge on the two-piece, top edge on wedge and hooks)
  - sound slots at both ends, level with the gap between the two boards (speaker space)
  - a wire channel in both USB-end corners: battery wire from the plug between the boards up into the back
  - large: open cavity for a battery (stick it with foam tape); two solid ribs stop the ESP32-S3 backing out
Uses build_case.py (same folder) as a library.
Run: freecadcmd build_case_family.py   -> stl/*.stl and step/*.step (print orientation)"""
import os, sys, math, json
os.environ['JOGDECK_LIB']='1'
HERE=os.path.dirname(os.path.abspath(__file__)); V2=os.path.dirname(HERE)
sys.path.insert(0,HERE)
import FreeCAD as A, Part, MeshPart
import build_case as C
V=A.Vector; box=C.box; poly=C.poly; prism_x=C.prism_x; prism_y=C.prism_y; mirror_y=C.mirror_y; fuse=C.fuse
CX0,CX1,CY0,CY1,OX0,OX1,OY0,OY1=C.CX0,C.CX1,C.CY0,C.CY1,C.OX0,C.OX1,C.OY0,C.OY1
ZF,CZ0,ZL,ZH=C.ZF,C.CZ0,C.ZL,C.ZH; YC=-C.PCB_W/2

# ================= parameters =================
EXTRA    = 10.0                  # extra depth of the large back (battery space)
# snaps (3 per side)
SNAPS    = ((15.5,14.0),(44.5,11.0),(56.5,11.0))   # (centre x, length)
SNAP_OUT = float(os.environ.get('JOGDECK_SNAP_OUT', 0.80))  # bump height; minus GAP_LIP 0.15 = interference. Too tight: lower, too loose: raise (0.1 per step)
SNAP_RET = float(os.environ.get('JOGDECK_SNAP_RET', 65.0))  # angle of the pull-out face to the wall; 45 = symmetric, higher holds harder
# pry notch (wheel end, half in each shell)
PRY      = (62.0, 70.0, 0.8, 1.2)                  # x0, x1, depth, height
# sound slots (45 deg points at both ends)
SND_W, SND_P = 1.4, 2.8
SND_USB  = ((-22.4, -3.4), (2.2, 11.2))
SND_WHL  = ((-20.6, -4.0), (5.6, 11.2))
# battery wire channels (USB-end corners, in the side walls)
WIRE_X   = (1.0, 4.6)            # 3.6 wide
WIRE_D   = 1.8                   # depth into the side wall (wall is 2.4)
RIB_X0   = 4.9                   # USB-end ribs end here, leaving the corner to the wire
# large back: solid ribs at the wheel end (stop the S3, 0.3 mm gap)
MOD_TOP  = 16.71                 # top of the ESP32-S3 module shield can
FIN_T    = 2.0                   # flat tip width of each rib (x)
FIN_GAP  = 0.3                   # gap between rib tip and shield can: no press, so the back is never pushed open
FIN_TIP_X= 59.0                  # x of the rib tip face (above the shield can)
FIN_Y    = ((-19.6,-13.6),(-11.8,-5.8))
# ========================================

def depth(thick): zb=ZH+C.BACK_AT_HIGH+(EXTRA if thick else 0.0); return zb, zb-C.PLATE
def outer(zb):
    b=box(OX0,OX1,OY0,OY1,ZF,zb)
    b=b.makeFillet(C.R_CORNER,[e for e in b.Edges if abs(e.Vertexes[0].Z-e.Vertexes[1].Z)>1])
    return b.makeChamfer(C.CHAMFER,[e for e in b.Edges if all(abs(v.Z-ZF)<0.01 for v in e.Vertexes) or all(abs(v.Z-zb)<0.01 for v in e.Vertexes)])
def snap(x,L,zc,grow=0.0):
    # -z face = lead-in (45 deg) met first when pressing on; +z face = holds when pulled (SNAP_RET)
    y=CY1+C.LIP_T; p=SNAP_OUT+grow; t=0.2; b=t+p; r=t+p/math.tan(math.radians(SNAP_RET))
    return prism_x([(y-0.3,zc-b),(y,zc-b),(y+p,zc-t),(y+p,zc+t),(y,zc+r),(y-0.3,zc+r)],x-L/2-grow,x+L/2+grow)
def snaps(grow=0.0):
    dz=min(1.25,C.LIP_H-(0.2+SNAP_OUT)-0.05)          # keep the whole bump on the lip
    L=[snap(x,l,(ZH if x<C.SEAM_MID_X else ZL)-dz,grow) for x,l in SNAPS]; return L+[mirror_y(s) for s in L]
def slot_x(y,z0,z1,x0,x1,w=SND_W):
    h=w/2; return prism_x([(y-h,z0+h),(y,z0),(y+h,z0+h),(y+h,z1-h),(y,z1),(y-h,z1-h)],x0,x1)
def slots(rng,x0,x1):
    (ya,yb),(za,zb)=rng; n=int((yb-ya-SND_W)//SND_P)+1; s=(yb-ya-(n-1)*SND_P)/2
    return [slot_x(ya+s+i*SND_P,za,zb,x0,x1) for i in range(n)]
def wire_grooves(z1):
    """vertical channel, 45 deg on the x=WIRE_X[0] side (faces down when the wedge prints on its end)"""
    a,b=WIRE_X; d=WIRE_D; g=[]
    for yc,yd in ((CY1-0.01,CY1+d),(CY0+0.01,CY0-d)):
        g.append(poly([V(a,yc,2.0),V(b,yc,2.0),V(b,yd,2.0),V(a+d,yd,2.0)]).extrude(V(0,0,z1-2.0)))
    return g
def pry(side=1):
    """side=1: +y bottom edge (two-piece); side=-1: -y edge (wedge and hooks, +y is covered)"""
    x0,x1,d,h=PRY; c=box(x0,x1,OY1-d,OY1+1,ZL-h/2,ZL+h/2)
    return c if side>0 else mirror_y(c)

def build_front():
    zb,cz1=depth(False); o=outer(zb); cav=box(CX0,CX1,CY0,CY1,CZ0,cz1)
    f=o.common(C.below()).cut(cav).cut(C.window())
    xp=(6.3,63.2); yp=3.2; posts=[]
    for xa,xb in ((CX0-0.3,xp[0]),(xp[1],CX1+0.3)):
        p=box(xa,xb,-yp,CY1+0.3,CZ0-0.3,0); posts+=[p,mirror_y(p)]
    f=fuse([f]+posts)
    lo=C.LIP_H+0.3
    rel=box(C.LIP_X[0]-0.15,C.LIP_X[1]+0.15,CY1-0.5,CY1+C.LIP_T+C.GAP_LIP,-60,60).cut(C.below(0,-lo))
    cut=[rel,mirror_y(rel)]+snaps(0.10)
    f=f.cut(Part.makeCompound(cut+C.openings()+slots(SND_USB,OX0-1,CX0+0.5)+wire_grooves(ZH+1)+[pry(1),pry(-1)]))
    return f.removeSplitter()

def fins(cz1):
    """two solid ribs at the wheel end: grow from the back plate and end wall, tip 0.3 mm short of the shield can, so the S3 cannot back out"""
    zt=MOD_TOP+FIN_GAP; L=[]; k=FIN_T
    xr=FIN_TIP_X+(cz1+0.3-zt)          # x where the 45 deg face meets the back plate
    for ya,yb in FIN_Y:
        L.append(prism_y([(FIN_TIP_X,zt),(FIN_TIP_X+k,zt),(xr+k,cz1+0.3),(FIN_TIP_X,cz1+0.3)],ya,yb).common(box(0,CX1+0.5,-40,10,0,60)))   # solid: flat face at x=FIN_TIP_X, 45 deg face toward the end wall
    return L
def build_back(thick):
    zb,cz1=depth(thick); o=outer(zb); cav=box(CX0,CX1,CY0,CY1,CZ0,cz1)
    b=o.cut(C.below(C.RAMP_GAP)).cut(cav)
    LX=C.LIP_X; lip=box(LX[0],LX[1],CY1,CY1+C.LIP_T,-60,60).common(C.below(C.RAMP_GAP,0.5)).cut(C.below(0,-C.LIP_H)).common(box(-50,200,-50,50,-50,cz1+0.2))
    add=[lip]; s=0.15; yp=3.2
    add+=[box(63.2,CX1-s,-yp,CY1-s,C.PCB_T+C.GAP_CLAMP,cz1+0.3), box(63.2,CX1+0.3,-yp,CY1+0.3,ZL+0.2,cz1+0.3)]
    add+=[box(RIB_X0,6.3,-1.9,CY1-s,C.S3_PCB_Z+C.GAP_S3,cz1+0.3), box(RIB_X0,6.3,-1.9,CY1+0.3,ZH+0.2,cz1+0.3)]
    add+=[mirror_y(a) for a in add]
    add+=[sn for sn in snaps()]
    if thick: add+=fins(cz1)
    b=fuse([b]+add)
    holes=[]
    for x,y in C.BUTTONS:
        z0=MOD_TOP if thick else cz1-1
        holes+=[Part.makeCylinder(C.BTN_D/2,zb-z0+1,V(x,y,z0)), Part.makeCone(C.BTN_D/2,C.BTN_D/2+0.6,0.6,V(x,y,zb-0.6))]
    b=b.cut(Part.makeCompound(C.openings()+holes+slots(SND_WHL,CX1-0.5,OX1+1)+wire_grooves(cz1)+[pry()]))
    return b.removeSplitter()

# ---------------- wedge ----------------
A_TILT, A_BACK, A_R, A_BTN_D = 25.0, 6.0, 3.0, 3.0
USB_Y=((-23.01,-14.07),(-11.56,-2.41))
def tilt(a):
    a=math.radians(a); m=A.Matrix(); m.A11,m.A21,m.A31=1,0,0; m.A12,m.A22,m.A32=0,-math.sin(a),-math.cos(a); m.A13,m.A23,m.A33=0,math.cos(a),-math.sin(a); return m
def hull_pts(pts,x0,x1):
    pts=sorted(set((round(y,4),round(z,4)) for y,z in pts))
    cr=lambda o,a,b:(a[0]-o[0])*(b[1]-o[1])-(a[1]-o[1])*(b[0]-o[0]); lo=[];up=[]
    for p in pts:
        while len(lo)>=2 and cr(lo[-2],lo[-1],p)<=0: lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(up)>=2 and cr(up[-2],up[-1],p)<=0: up.pop()
        up.append(p)
    return prism_x(lo[:-1]+up[:-1],x0,x1)
def a_pose(zb):
    m=tilt(A_TILT); o=outer(zb); o.transformShape(m); mm=A.Matrix(m); mm.move(V(0,0,-o.BoundBox.ZMin)); return mm
def usb_roof(cz1,thick,c=0.4):
    """the USB end wall is a ceiling when printed on its end: fill it with 45 deg triangles, except the wire corners"""
    z1=cz1+0.01; L=[]
    def tri(za,ya,yb):
        t=z1-za; return prism_y([(CX0-0.01,z1),(CX0-0.01,za),(CX0+t,z1)],ya,yb)
    L.append(tri(ZH,USB_Y[0][1]+c,USB_Y[1][0]-c))
    for ya,yb in USB_Y: L.append(tri(17.3,ya-c,yb+c))
    if not thick:
        for ya,yb in ((CY0,USB_Y[0][0]-c),(USB_Y[1][1]+c,CY1)): L.append(tri(max(ZH,z1-2.2),ya,yb))
    else:
        for yw,sg in ((CY1,-1),(CY0,1)):
            L.append(poly([V(CX0-0.01,yw,ZH),V(WIRE_X[0]-0.05,yw,ZH),V(CX0-0.01,yw+sg*(WIRE_X[0]-0.05-CX0),ZH)]).extrude(V(0,0,z1-ZH)))
    return L
def build_a(F,B,thick):
    zb,cz1=depth(thick); m=a_pose(zb); mi=m.inverse()
    o=outer(zb); oo=o.copy(); oo.transformShape(m); bb=oo.BoundBox
    bx=box(OX0,OX1,OY0,OY1,ZF,zb); bx.transformShape(m)
    w=hull_pts([(v.Y,v.Z) for v in bx.Vertexes]+[(bb.YMin,0),(bb.YMax+A_BACK,0)],bb.XMin,bb.XMax)
    w=w.makeFillet(A_R,[e for e in w.Edges if len(e.Vertexes)==2 and abs(e.Vertexes[0].X-e.Vertexes[1].X)>1])
    w.transformShape(mi); w=w.cut(o).cut(C.below(C.RAMP_GAP))
    z0=15.9; z1=cz1+0.01                                   # 45 deg braces under the ribs (start above the header pins)
    st=prism_y([(6.29,z0),(6.29,z1),(6.29+(z1-z0),z1)],-1.9,CY1-0.15); st=[st,mirror_y(st)]
    body=B.fuse([w]+usb_roof(cz1,thick)+st).removeSplitter()
    r=A_BTN_D/2; k=r/math.sqrt(2); zs=MOD_TOP if thick else cz1-0.5
    holes=[Part.makeCylinder(r,80,V(x,y,zs)).fuse(poly([V(x,y,zs),V(x-k,y-k,zs),V(x-r*math.sqrt(2),y,zs),V(x-k,y+k,zs)]).extrude(V(0,0,80))) for x,y in C.BUTTONS]
    body=body.cut(Part.makeCompound(holes+slots(SND_WHL,CX1-0.5,OX1+1)+wire_grooves(cz1)+[pry(-1)])).removeSplitter()
    return body,m

def stand(thick):
    zb,cz1=depth(thick); old=(C.ZB,C.CZ1); C.ZB,C.CZ1=zb,cz1
    try: return C.stand(), C.case_on_stand()
    finally: C.ZB,C.CZ1=old

# ---------------- export ----------------
def onbed(s,kind):
    s=s.copy()
    if kind=='back': s.rotate(V(0,0,0),V(1,0,0),180)
    if kind=='end-down': s.rotate(V(0,0,0),V(0,1,0),90)
    if kind=='stand': s.rotate(V(0,0,0),V(0,1,0),-90)
    b=s.BoundBox; s.translate(V(-b.XMin,-b.YMin,-b.ZMin)); return s
NAMES={'front':'front','std-back':'back-standard','thick-back':'back-large','std-stand':'stand-standard','thick-stand':'stand-large',
       'std-a-body':'wedge-standard','thick-a-body':'wedge-large','std-hook6':'laptop-standard','thick-hook6':'laptop-large',
       'std-hook19':'monitor-standard','thick-hook19':'monitor-large'}
def write(s,name):
    assert s.isValid() and len(s.Solids)==1,(name,s.isValid(),len(s.Solids))
    if name not in NAMES and '-hook' in name:   # another screen thickness from SCREENS: screen25-standard etc.
        d,t=name.split('-hook'); name2='screen%s-%s'%(t,'large' if d=='thick' else 'standard')
    else: name2=NAMES.get(name,name)
    n='jogdeck-case-'+name2
    os.makedirs(V2+'/stl',exist_ok=True); os.makedirs(V2+'/step',exist_ok=True)
    s.exportStep('%s/step/%s.step'%(V2,n))
    MeshPart.meshFromShape(Shape=s,LinearDeflection=0.02,AngularDeflection=0.15).write('%s/stl/%s.stl'%(V2,n))
    b=s.BoundBox; print('%-32s %6.2f x %6.2f x %6.2f  %5.2f cm3'%(n,b.XLength,b.YLength,b.ZLength,s.Volume/1000))
def render_mesh(parts,cid): pass   # renders are made outside the repo
def build_all():
    F=build_front(); R={'front':F}
    for thick in (False,True):
        t='thick' if thick else 'std'
        B=build_back(thick); ST,M=stand(thick); body,m=build_a(F,B,thick)
        R[t]=dict(back=B,stand=ST,M=M,abody=body,am=m)
    return R

if __name__ in ('__main__','build_case_family') and not os.environ.get('JOGDECK_V2_LIB'):
    BL,TE='#1E1F21','#14898F'; I=A.Matrix()
    R=build_all(); F=R['front']
    write(onbed(F,'front'),'front')
    for t in ('std','thick'):
        r=R[t]
        write(onbed(r['back'],'back'),t+'-back'); write(onbed(r['stand'],'stand'),t+'-stand'); write(onbed(r['abody'],'end-down'),t+'-a-body')
        render_mesh({'front':(F,r['M'],BL),'back':(r['back'],r['M'],TE),'stand':(r['stand'],I,BL)},'%s_case'%t)
        render_mesh({'front':(F,r['am'],BL),'body':(r['abody'],r['am'],TE)},'%s_a'%t)
