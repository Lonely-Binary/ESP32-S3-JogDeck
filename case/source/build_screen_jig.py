# -*- coding: utf-8 -*-
"""JogDeck screen-fitting jig: lay the display glass side down in the pocket, with thin double-sided tape on its
back, then lower the screen board (screen side down) into the frame and press: the display sticks on in the
right place. One part, printed bottom down, no overhangs, any colour.
Frame: the board's STEP coordinates (x 0 at the USB end .. 69.6 at the wheel end, glass face z -2.81,
screen board front z 0).
Run: freecadcmd build_screen_jig.py  -> ../stl/jogdeck-screen-jig.stl and ../step/jogdeck-screen-jig.step"""
import os, sys
import FreeCAD as A, Part, MeshPart
V=A.Vector
def box(x0,x1,y0,y1,z0,z1): return Part.makeBox(x1-x0,y1-y0,z1-z0,V(x0,y0,z0))
OUT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# ================= parameters =================
PCB      = (0.0, 69.6, -25.4, 0.0)        # screen board outline x0 x1 y0 y1
DISP     = (2.23, 64.73, -21.65, -3.75)   # display outline
GLASS_Z  = -2.81                          # glass face (pocket floor)
FIT_D    = 0.20     # display pocket clearance per side
FIT_P    = 0.25     # board frame clearance per side
FLOOR    = 1.6      # thickness under the pocket
WALL     = 3.0      # frame wall
GUIDE    = 3.0      # frame height above the board front (board 1.6 + 1.4 lead-in)
LEDGE_Z  = 0.0      # ledge under the board front (tape thickness ignored)
FPC      = (64.5, 66.6, -17.5, -5.2)      # room for the display ribbon bend
HDR_X    = (7.0, 62.3)                    # header solder joints stick out 1.8 mm on the front: room along both long sides
HDR_Y    = ((-1.9, -0.65), (-24.75, -23.5))
HDR_Z    = -2.3
WHEEL_Y  = (-19.85, -4.8)                 # the wheel overhangs the board: gap in the wheel-end wall
WHEEL_Z  = 0.6
FINGER   = (28.0, 42.0)                   # finger notches in both long sides
PUSH_D   = 8.0                            # push-out hole in the pocket floor
CORNER_D = 1.6                            # corner reliefs (the glass corners don't ride on a radius)
# ========================================
def build():
    x0,x1,y0,y1=PCB; g=FIT_P; zb=GLASS_Z-FLOOR; zt=LEDGE_Z+GUIDE
    o=box(x0-g-WALL,x1+g+WALL,y0-g-WALL,y1+g+WALL,zb,zt)
    o=o.makeFillet(3.0,[e for e in o.Edges if abs(e.Vertexes[0].Z-e.Vertexes[1].Z)>1])
    cut=[box(x0-g,x1+g,y0-g,y1+g,LEDGE_Z,zt+1)]                       # board frame
    a,b,c,d=DISP; f=FIT_D
    cut.append(box(a-f,b+f,c-f,d+f,GLASS_Z,zt+1))                     # display pocket
    cut.append(box(FPC[0],FPC[1],FPC[2],FPC[3],GLASS_Z,zt+1))         # ribbon
    for ya,yb in HDR_Y: cut.append(box(HDR_X[0],HDR_X[1],ya,yb,HDR_Z,zt+1))
    cut.append(box(x1-1,x1+g+WALL+1,WHEEL_Y[0],WHEEL_Y[1],WHEEL_Z,zt+1))
    fa,fb=FINGER
    cut.append(box(fa,fb,y0-g-WALL-1,y0+2.0,HDR_Z,zt+1)); cut.append(box(fa,fb,y1-2.0,y1+g+WALL+1,HDR_Z,zt+1))
    cut.append(Part.makeCylinder(PUSH_D/2,20,V((a+b)/2,(c+d)/2,zb-1)))
    for xx in (a-f,b+f):
        for yy in (c-f,d+f): cut.append(Part.makeCylinder(CORNER_D/2,20,V(xx,yy,GLASS_Z)))
    for xx in (x0-g,x1+g):
        for yy in (y0-g,y1+g): cut.append(Part.makeCylinder(CORNER_D/2,20,V(xx,yy,LEDGE_Z)))
    return o.cut(Part.makeCompound(cut)).removeSplitter()

if __name__ in ('__main__','build_screen_jig'):
    s=build(); assert s.isValid() and len(s.Solids)==1
    t=s.copy(); b=t.BoundBox; t.translate(V(-b.XMin,-b.YMin,-b.ZMin))
    t.exportStep(OUT+'/step/jogdeck-screen-jig.step')
    MeshPart.meshFromShape(Shape=t,LinearDeflection=0.02,AngularDeflection=0.15).write(OUT+'/stl/jogdeck-screen-jig.stl')
    print('jig %.1f x %.1f x %.1f  %.2f cm3'%(b.XLength,b.YLength,b.ZLength,s.Volume/1000))
