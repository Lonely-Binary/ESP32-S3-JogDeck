# -*- coding: utf-8 -*-
"""JogDeck screen-top hook: the shared front shell + a back with a hook, one piece, no moving parts.
Hook section (seen from the USB end): a plate under the case, a short front lip on the screen bezel,
  a longer back leg against the back of the screen. The lip goes LIP_D down and is flush with the case front.
  slot = screen thickness + GAP. The leg stops it tipping back, the lip stops it tipping forward.
The pry notch is the one on the top edge; the plate covers the bottom one.
Print on the wheel end like the wedge; the hook is a straight prism along x, no supports.
Run: freecadcmd build_screen_hook.py -> stl/ and step/ (laptop 6 mm, monitor 19 mm, standard and large)"""
import os, sys, math
os.environ['JOGDECK_V2_LIB']='1'
H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,H)
import FreeCAD as A, Part
import build_case_family as T
C=T.C; V=A.Vector; box=C.box; prism_x=C.prism_x; prism_y=C.prism_y; mirror_y=C.mirror_y; poly=C.poly

# ================= parameters =================
SCREENS = {6: 15.0, 19: 20.0}    # screen top thickness (mm) : back leg length (mm). Add a line for another screen
GAP     = 0.4                    # slot is this much wider than the screen (0.5 mm foam tape takes it up)
PL      = 2.4                    # plate thickness
LT      = 2.0                    # front lip thickness
LIP_D   = 4.0                    # how far the lip comes down over the bezel
LEGT    = 2.4                    # back leg thickness
TIP     = 0.8                    # lead-in chamfer on the lip and leg tips
IC      = 0.8                    # chamfer in the two inside corners (screen edges are rounded)
SEAT    = 0.15                   # gap between the plate and the front shell (it slides off along -z)
# ========================================

def geom(thick,t):
    zb,cz1=T.depth(thick); P0=C.OY1+SEAT; P1=P0+PL
    zf0=C.ZF; zf1=zf0+LT; zb0=zf1+t+GAP; zb1=zb0+LEGT; ze=max(zb,zb1)
    return dict(zb=zb,cz1=cz1,P0=P0,P1=P1,zf0=zf0,zf1=zf1,zb0=zb0,zb1=zb1,ze=ze)
def hook(thick,t):
    g=geom(thick,t); P0,P1=g['P0'],g['P1']; L=SCREENS[t]
    p=[(P0,g['zf0']),(P0,g['ze'])]
    if g['ze']-g['zb1']>0.01: p+=[(P1,g['ze']),(P1,g['zb1'])]
    p+=[(P1+L,g['zb1']),(P1+L,g['zb0']+TIP),(P1+L-TIP,g['zb0']),(P1+IC,g['zb0']),(P1,g['zb0']-IC),
        (P1,g['zf1']+IC),(P1+IC,g['zf1']),(P1+LIP_D-TIP,g['zf1']),(P1+LIP_D,g['zf1']-TIP),(P1+LIP_D,g['zf0'])]
    hk=prism_x(p,C.OX0,C.OX1)
    # close the SEAT gap only under the back shell, full length (also fills the corner radius at the bed)

    conn=box(C.OX0,C.OX1,C.CY1+0.05,P0+0.01,C.ZF,g['zb']-C.CHAMFER-0.1).cut(C.below(C.RAMP_GAP))
    return hk,conn
def build_hook(F,B,thick,t):
    g=geom(thick,t); zb,cz1=g['zb'],g['cz1']; hk,conn=hook(thick,t)
    z0=15.9; z1=cz1+0.01                                     # 45 deg braces under the USB-end ribs (as on the wedge)
    st=prism_y([(6.29,z0),(6.29,z1),(6.29+(z1-z0),z1)],-1.9,C.CY1-0.15); st=[st,mirror_y(st)]
    # 45 deg feet in the two wheel-end corners (the radius would overhang right at the bed)
    X1,Y1,R_=C.OX1,C.OY1,C.R_CORNER; h=R_*(1-math.sqrt(0.5))
    ft=poly([V(X1,Y1-R_-0.05,0),V(X1,Y1-2*h,0),V(X1-h,Y1-h,0),V(X1-0.3,Y1-R_-0.05,0)]).extrude(V(0,0,zb-C.CHAMFER-0.1))
    ft=ft.cut(C.below(C.RAMP_GAP)); feet=[ft,mirror_y(ft)]
    body=B.fuse([hk,conn]+feet+T.usb_roof(cz1,thick)+st).removeSplitter()
    r=T.A_BTN_D/2; k=r/math.sqrt(2); zs=T.MOD_TOP if thick else cz1-0.5
    holes=[Part.makeCylinder(r,80,V(x,y,zs)).fuse(poly([V(x,y,zs),V(x-k,y-k,zs),V(x-r*math.sqrt(2),y,zs),V(x-k,y+k,zs)]).extrude(V(0,0,80))) for x,y in C.BUTTONS]
    body=body.cut(Part.makeCompound(holes+T.slots(T.SND_WHL,C.CX1-0.5,C.OX1+1)+T.wire_grooves(cz1)+[T.pry(-1)])).removeSplitter()
    return body
def screen_slab(thick,t,depth=60.0,x=(-45,115)):
    g=geom(thick,t); return box(x[0],x[1],g['P1'],g['P1']+depth,g['zf1'],g['zf1']+t)
def pose():
    m=T.tilt(0.0); return m                                   # upright: screen to the user, plate down

if __name__ in ('__main__','build_screen_hook') and not os.environ.get('JOGDECK_HOOK_LIB'):
    import json, MeshPart
    BL,TE,GR='#1E1F21','#14898F','#B9BCC1'
    R=T.build_all(); F=R['front']
    for thick in (False,True):
        tn='thick' if thick else 'std'; B=R[tn]['back']
        for t in SCREENS:
            body=build_hook(F,B,thick,t); nm='%s-hook%d'%(tn,t)
            T.write(T.onbed(body,'end-down'),nm)
            m=pose(); sl=screen_slab(thick,t); q=sl.copy(); q.transformShape(m); mm=A.Matrix(m); mm.move(V(0,0,-q.BoundBox.ZMin))
            T.render_mesh({'front':(F,mm,BL),'body':(body,mm,TE),'screen':(sl,mm,GR)},'%s_hook%d'%(tn,t))
