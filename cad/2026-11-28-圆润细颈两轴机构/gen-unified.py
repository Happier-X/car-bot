# -*- coding: utf-8 -*-
"""Single-entry generator for the final rounded two-axis mechanism.

Edit this body only. It writes a SolidCraft JSON command stream to
car-bot-rounded-2axis.json. Frame: +Z up, -Y toward the screen, +X right,
origin at head-shell bottom centre. Dimensions are mm.

This is still a geometry/space model, not a print or strength certificate.
Bearings, screws, bearing seats and the screen bezel are modelled as explicit
parts with clearance or press-fit interfaces. The cable route is fully internal:
torso cavity -> hollow yaw shaft -> neck bore and flexible boot -> head cavity.
The external
shell has no side cable port or exposed conduit. Flexible-cable deformation is
still not solved.
"""
import json
from pathlib import Path
C=[]
def box(n,l,w,h,c):C.append({'command':'solid.box','params':{'body_name':n,'length':l,'width':w,'height':h,'corner':c}})
def cyl(n,d,h,b,axis='Z'):C.append({'command':'solid.cylinder','params':{'body_name':n,'diameter':d,'height':h,'base':b,'axis':axis}})
def cut(t,tools):C.append({'command':'solid.combine','params':{'target':t,'tools':tools,'operation':'cut'}})
def join(t,tools):C.append({'command':'solid.combine','params':{'target':t,'tools':tools,'operation':'join'}})
def fillet(b,pts,r,chain=False):C.append({'command':'solid.fillet','params':{'body':b,'edges':pts,'radius':r,'tangent_chain':chain}})

# ---------------- head shell and display ----------------
# 64 x 40 x 46, outer z 30..76. The 56 mm bottom slot lets the 50 mm board in
# and lets the two pitch posts pass without touching the shell.
box('head',64,40,46,[-32,-20,30])
fillet('head',[[32,20,53],[-32,20,53],[32,-20,53],[-32,-20,53]],11)
fillet('head',[[0,20,76],[0,20,30]],7,True)
box('head_cavity',59,35,41.5,[-29.5,-17.5,32]); cut('head',['head_cavity'])
box('window_tool',47,8,39,[-23.5,-24,31.5]); fillet('window_tool',[[23.5,-24,67.5],[23.5,-24,34.5],[-23.5,-24,67.5],[-23.5,-24,34.5]],3); cut('head',['window_tool'])
box('bezel_recess',54.4,1.6,44.4,[-27.2,-20.1,28.8]); cut('head',['bezel_recess'])
# The slot stops at y 17.5 so the head keeps its rear wall: an open rear showed
# the harness and the carrier from behind. The wall's inner face sweeping onto the
# carrier past -27 deg is now the over-travel arrest, so the loose stops are gone.
box('bottom_slot',56,37.5,17,[-28,-20,28]); cut('head',['bottom_slot'])
box('screen',45.5,1.5,37.3,[-22.75,-19,32.35])
# Rear screen pads: the display lands on these, not on a tapered cavity wall.
for i,(x,z) in enumerate([(-20,33), (20,33), (-20,68), (20,68)]):
    box('screen_pad_%d'%i,3,1,3,[x-1.5,-17.5,z-1.5])

# ---------------- board tray and four real hole locations ----------------
box('pcb',50,1.6,36,[-25,-14.3,33])
# Board holes and bosses sit at x +-17.5: at +25 deg a boss at +-19 sweeps out to
# x 22 and clips the carrier arms, whose inner faces are at x +-21.5.
for i,(x,z) in enumerate([(-17.5,39),(17.5,39),(-17.5,63),(17.5,63)]):
    cyl('pcb_hole_%d'%i,2.2,2,(x,-14.4,z),'Y')
cut('pcb',[f'pcb_hole_{i}' for i in range(4)])
# Rear shelf spans z 42..60 only. Below 42 it would swing into the carrier arms at
# +25 deg; above 60 it would swing into the pitch servo's front face at -26 deg.
box('pcb_tray',58,2.0,18,[-29,-12.7,42])
box('pcb_rail_l',2,4,29,[-31,-12.7,40]); box('pcb_rail_r',2,4,29,[29,-12.7,40])
for i,(x,z) in enumerate([(-17.5,39),(17.5,39),(-17.5,63),(17.5,63)]):
    box('pcb_boss_%d'%i,6,3,4,[x-3,-12.7,z-2])
join('head',['pcb_tray','pcb_rail_l','pcb_rail_r','pcb_boss_0','pcb_boss_1','pcb_boss_2','pcb_boss_3',
             'screen_pad_0','screen_pad_1','screen_pad_2','screen_pad_3'])
# Connector keep-outs remain named reservations, not selected parts.
# USB-C: the receptacle sits on the rear face of the board at its left edge, so
# the plug axis is y -11.4, z 46. Its 12.35 x 6.5 overmold cannot pass a window
# sized only for the 6.5 mm plug tip, so the side wall is opened to the overmold
# section and the board tray is notched behind the receptacle. Each port cut is
# 0.2 mm larger than this reservation on every side, so they never share a face.
box('usb_keepout',7.4,6.5,12.35,[-32.6,-14.65,39.825])
box('usb_port_window',7.8,6.9,12.75,[-32.8,-14.85,39.625]); cut('head',['usb_port_window'])
box('usb_receptacle_notch',4.0,3.0,9.2,[-25.4,-12.9,41.4]); cut('head',['usb_receptacle_notch'])
box('servo_connector_keepout',6,4,8,[17,-12.3,28])
# Display tail: the FPC leaves the bottom edge of the panel and folds back into
# the board connector. It stays in the 3.2 mm gap between the panel back face
# (y -17.5) and the board front face (y -14.3), and clear of the right-hand
# screen pads at x 18.5..21.5. Confirm the tail position on the panel drawing.
box('screen_flex_keepout',6,2.9,12,[12,-17.4,28])

# ---------------- screen bezel: real removable frame, screws, gasket gap ----------------
# Outer 54 x 44, opening 44.3 x 36.1, 2.5 thick. The 0.6 mm lip sits in front of
# the screen border with a 0.1 mm modeled gap for a 0.4 mm foam gasket; no press fit.
box('screen_bezel',54,2.5,40.9,[-27,-21.6,32.1])
box('bezel_opening',44.3,6,36.1,[-22.15,-23,32.95]); cut('screen_bezel',['bezel_opening'])
box('bezel_flex_notch',6,4,2.6,[12,-23,32.1]); cut('screen_bezel',['bezel_flex_notch'])
for i,(x,z) in enumerate([(-25.5,34),(25.5,34),(-25.5,71.5),(25.5,71.5)]):
    cyl('bezel_screw_%d'%i,2.4,5,(x,-22.6,z),'Y')
for i,(x,z) in enumerate([(-25.5,34),(25.5,34),(-25.5,71.5),(25.5,71.5)]):
    cyl('bezel_cb_%d'%i,4.0,1.3,(x,-21.6,z),'Y')
cut('screen_bezel',[f'bezel_screw_{i}' for i in range(4)]+[f'bezel_cb_{i}' for i in range(4)])
# Four M2 self-tapping bosses behind the bezel, outside the display outline.
# Bosses now carry M2 heat-set inserts: 5.0 mm OD boss, 3.2 mm insert pocket.
for i,(x,z,yb,hb) in enumerate([(-25.5,34,-19.1,4.6),(25.5,34,-19.1,4.6),(-25.5,71.5,-18.5,6.5),(25.5,71.5,-18.5,6.5)]):
    cyl('bezel_boss_%d'%i,5.0,hb,(x,yb,z),'Y')
join('head',[f'bezel_boss_{i}' for i in range(4)])
for i,(x,z,yb,hb) in enumerate([(-25.5,34,-19.1,4.0),(25.5,34,-19.1,4.0),(-25.5,71.5,-18.5,4.0),(25.5,71.5,-18.5,4.0)]):
    cyl('bezel_insert_pocket_%d'%i,3.2,hb,(x,yb,z),'Y')
cut('head',[f'bezel_insert_pocket_{i}' for i in range(4)])
# Brass M2 heat-set inserts, modelled as rings so the screw bore is real.
for i,(x,z,yb,hb) in enumerate([(-25.5,34,-19.1,4.0),(25.5,34,-19.1,4.0),(-25.5,71.5,-18.5,4.0),(25.5,71.5,-18.5,4.0)]):
    cyl('bezel_insert_%d'%i,3.15,hb,(x,yb,z),'Y')
    cyl('bezel_insert_bore_%d'%i,2.2,hb,(x,yb,z),'Y')
    cut('bezel_insert_%d'%i,[f'bezel_insert_bore_{i}'])
# M2 x 8 socket-head screws, shown in place. Head sits in the bezel counterbore.
for i,(x,z) in enumerate([(-25.5,34),(25.5,34),(-25.5,71.5),(25.5,71.5)]):
    # M2 x 5: 2.5 mm bezel + 2.5 mm thread engagement in the insert; the shank
    # stops inside the 4 mm insert instead of passing into the head boss.
    cyl('bezel_screw_shank_%d'%i,2.0,5.0,(x,-20.3,z),'Y')
    cyl('bezel_screw_head_%d'%i,3.8,1.3,(x,-21.6,z),'Y')
# Flex leaves the display at its lower edge and passes behind the bezel.
box('head_flex_exit',6,8,5,[12,-21,28.2]); cut('head',['head_flex_exit'])

# ---------------- internal pitch bearing housings, part of the head shell ----------------
# The 686ZZ outer rings sit inside the head, not in the yaw-carrier posts. The
# housing is a 2.4 mm cylindrical wall merged into a back block and floor that
# grow from the head inner wall. The outer face is a separate internal cap so
# the bearing can be inserted from outside the housing before the head is fitted.
# No screw, snap ring or axle reaches the outer skin.
for side,x,capx in (('l',-19,-21),('r',12,19)):
    cyl('pitch_housing_%s'%side,18,7,[x,0,51],'X')
    box('pitch_housing_block_%s'%side,7,7,18,[x,11,42])
    box('pitch_housing_rib_%s'%side,7,2.5,2,[x,8.5,49])
    join('head',['pitch_housing_%s'%side,'pitch_housing_block_%s'%side,'pitch_housing_rib_%s'%side])
    cyl('pitch_housing_bore_%s'%side,13.2,7,[x,0,51],'X')
    cut('head',['pitch_housing_bore_%s'%side])
    cyl('pitch_snap_groove_%s'%side,14.8,0.6,[-14 if side=='l' else 13.4,0,51],'X')
    cut('head',['pitch_snap_groove_%s'%side])
# Right-hand servo drive ring, added after the bearing bore is cut so it does
# not close the bearing insertion path. It is a ring, not a solid boss.
cyl('pitch_horn',11,1.5,[11.4,0,51],'X'); join('head',['pitch_horn'])
cyl('horn_bore',6.4,1.5,[11.4,0,51],'X'); cut('head',['horn_bore'])

# ---------------- pitch servo envelope ----------------
# The case sits with its output axis 6.0 mm above the case bottom, which puts the
# case high in the head and leaves the bundle room to turn underneath. The output
# axis itself is fixed at z 51 by the pitch bearings. Check the offset on the real
# servo: a centred output moves the case down 5 mm and the board would clip it.
box('pitch_servo',22.5,12.2,22.8,[-11.25,-5.1,45.0])

# ---------------- yaw carrier: hub above the neck, arms inside the head ----------------
# The hub sits in the head's 56 x 40 bottom opening, so the whole rotating frame
# is hidden once the head is on; from outside only the fixed neck shows.
# The collar is only 10.8 across: at +25 deg the board's bottom corner sweeps to
# 5.65 mm from the yaw axis at this height, so a wider collar would be hit.
cyl('yaw_carrier',10.8,3.5,[0,0,33]); cyl('yaw_hub_bore',7.8,3.5,[0,0,33],'Z'); cut('yaw_carrier',['yaw_hub_bore'])
# Crossbar starts at y -2: the PCB's bottom-rear corner sweeps to y -5 at +25 deg.
box('crossbar_l',14,9,3.5,[-22,-2,33]); box('crossbar_r',14,9,3.5,[8,-2,33])
# Arms stay inside the head's side wall: the head's rotating material is at
# |x| >= 28 (skirt) and x is invariant under pitch about X, so the arms cannot be
# reached. Front face at y -7.6 keeps the USB-C overmold clear.
# Front face at y -5.2: at +25 deg the board's slab sweeps through y -5.65..-8.8 at
# this height, so an arm reaching further forward would be hit.
box('arm_l',6.1,12.2,23.5,[-27.6,-5.2,33]); box('arm_r',6.1,12.2,23.5,[21.5,-5.2,33])
join('yaw_carrier',['crossbar_l','crossbar_r','arm_l','arm_r'])
for side,x in (('l',-27.6),('r',21.5)):
    # 6.0 H7: the pitch pin's shoulder is pressed in here, so the arm carries the
    # pitch load instead of the pin floating (see pitch bearing hardware).
    cyl('post_axle_hole_%s'%side,6.0,6.1,[x,0,51],'X')
cut('yaw_carrier',['post_axle_hole_l','post_axle_hole_r'])
# M3 set screw clamps the hub onto the hollow shaft, entered from inside the head.
cyl('yaw_hub_set',2.5,8,[0,-6,34.75],'Y'); cut('yaw_carrier',['yaw_hub_set'])

# ---------------- pitch bearing hardware: internal 686ZZ, caps, shoulder pins ----------------
# Outer rings are in the head; caps close the outboard side from inside the head.
cyl('pitch_bearing_cap_l',18,2,[-21,0,51],'X'); cyl('pitch_bearing_cap_l_bore',6.4,2,[-21,0,51],'X'); cut('pitch_bearing_cap_l',['pitch_bearing_cap_l_bore'])
cyl('pitch_bearing_cap_r',18,2,[19,0,51],'X'); cyl('pitch_bearing_cap_r_bore',6.4,2,[19,0,51],'X'); cut('pitch_bearing_cap_r',['pitch_bearing_cap_r_bore'])
cyl('pitch_bearing_l',13,5,[-19,0,51],'X'); cyl('pitch_bearing_l_bore',6.05,5,[-19,0,51],'X'); cut('pitch_bearing_l',['pitch_bearing_l_bore'])
cyl('pitch_bearing_r',13,5,[14,0,51],'X'); cyl('pitch_bearing_r_bore',6.05,5,[14,0,51],'X'); cut('pitch_bearing_r',['pitch_bearing_r_bore'])
# Shoulder pin: D5.98 x 15 shoulder pressed into the arm's 6.0 H7 hole, with an
# integral D8 x 1 flange at the inboard end. The flange bears on the 686ZZ inner
# ring and stops the pin migrating inward; the pressed fit stops it pulling out.
# This replaces the loose D8 collar, which sat on the pin but retained nothing.
cyl('pitch_axle_l',5.98,15,[-27.6,0,51],'X'); cyl('pitch_axle_flange_l',8,1,[-14,0,51],'X')
join('pitch_axle_l',['pitch_axle_flange_l'])
cyl('pitch_axle_r',5.98,15,[12.6,0,51],'X'); cyl('pitch_axle_flange_r',8,1,[13,0,51],'X')
join('pitch_axle_r',['pitch_axle_flange_r'])
# Internal circlip, ID 12.6 so it actually bears on the 13 mm outer ring face;
# at 13.2 it cleared the ring by 0.1 mm and retained nothing.
cyl('pitch_snap_l',14.8,0.6,[-14,0,51],'X'); cyl('pitch_snap_l_bore',12.6,0.6,[-14,0,51],'X'); cut('pitch_snap_l',['pitch_snap_l_bore'])
cyl('pitch_snap_r',14.8,0.6,[13.4,0,51],'X'); cyl('pitch_snap_r_bore',12.6,0.6,[13.4,0,51],'X'); cut('pitch_snap_r',['pitch_snap_r_bore'])

# ---------------- torso: squat rounded body on a thin plinth ----------------
# Silhouette: rounded rectangular body, plate 1 mm proud on every side, slim
# neck into a flared collar. One printed shell; the plate is the floor, so no
# separate cartridge, caps or upright remain.
TW,TD,TH,TB = 60,52,52,-38.5
TT = TB+TH                                     # 13.5 = body top
box('torso',TW,TD,TH,[-30,-26,TB])
fillet('torso',[[30,26,-12],[-30,26,-12],[30,-26,-12],[-30,-26,-12]],8)
fillet('torso',[[0,-26,TT],[0,-26,TB]],1.8,True)
box('torso_cavity',55,47,48.5,[-27.5,-23.5,TB])
fillet('torso_cavity',[[27.5,23.5,-30],[-27.5,23.5,-30],[27.5,-23.5,-30],[-27.5,-23.5,-30]],5.5)
cut('torso',['torso_cavity'])
# Yaw bearing boss at D26 instead of D25: 1.95 mm wall around the 608ZZ seat,
# not 1.45, which is where a pressed outer ring splits a print.
cyl('torso_yaw_boss',26,25.2,[0,0,-11.7]); join('torso',['torso_yaw_boss'])
cyl('torso_yaw_bore',22.1,22.1,[0,0,-11.7]); cut('torso',['torso_yaw_bore'])
# Internal circlip groove under the lower 608ZZ stops the outer ring dropping
# out; the D14 step at the top of the bore stops the upper ring.
cyl('torso_snap_groove',23.4,1.1,[0,0,-11.7]); cut('torso',['torso_snap_groove'])
cyl('torso_collar_pocket',14,2.0,[0,0,10.4]); cut('torso',['torso_collar_pocket'])
# Neck: D12.4 column ending at z 28. It has to stop there. At +25 deg the head's
# rear-bottom parts swing inboard to y -5 while still below z 28.7, so any neck
# material in that band would be hit; the soft boot covers the rest up to the
# head floor at z 30. Bore D8.4 leaves a 2.0 mm wall and takes the shaft.
# The column now runs straight from the flat top face, with one R4 fillet at its
# root. The old D29 -> D12.4 flared cone read as a loudspeaker from every angle;
# the top face is meant to look flat with only a rounded neck root on it.
cyl('neck_column',12.4,14.5,[0,0,13.5]); join('torso',['neck_column'])
fillet('torso',[[6.2,0,13.5]],4.0)
cyl('neck_bore',8.4,15.6,[0,0,12.4]); cut('torso',['neck_bore'])

# ---------------- thin plinth: 1 mm proud, four M2 screws ----------------
box('bottom_plate',62,54,2.5,[-31,-27,-41])
fillet('bottom_plate',[[31,27,-39.75],[-31,27,-39.75],[31,-27,-39.75],[-31,-27,-39.75]],9)
fillet('bottom_plate',[[0,-27,-38.5]],1.2,True)
PLATE_XZ = [(-25.5,-20.5),(25.5,-20.5),(-25.5,20.5),(25.5,20.5)]
for i,(x,y) in enumerate(PLATE_XZ):
    cyl('plate_hole_%d'%i,2.4,3,[x,y,-41.2],'Z')
    cyl('plate_cb_%d'%i,4.3,1.2,[x,y,-41.0],'Z')
cut('bottom_plate',[f'plate_hole_{i}' for i in range(4)]+[f'plate_cb_{i}' for i in range(4)])
# Bosses stand in the cavity corner and merge into both walls of the R5.5 corner.
for i,(x,y) in enumerate(PLATE_XZ):
    cyl('plate_boss_%d'%i,5.5,7.0,[x,y,TB],'Z')
join('torso',[f'plate_boss_{i}' for i in range(4)])
for i,(x,y) in enumerate(PLATE_XZ):
    cyl('plate_insert_pocket_%d'%i,3.2,4.0,[x,y,TB],'Z')
cut('torso',[f'plate_insert_pocket_{i}' for i in range(4)])
# M2 heat-set inserts (4.0 long) and M2 x 5.4 countersunk screws.
for i,(x,y) in enumerate(PLATE_XZ):
    cyl('plate_insert_%d'%i,3.15,4.0,[x,y,TB],'Z')
    cyl('plate_insert_bore_%d'%i,2.2,4.0,[x,y,TB],'Z')
    cut('plate_insert_%d'%i,[f'plate_insert_bore_{i}'])
for i,(x,y) in enumerate(PLATE_XZ):
    cyl('plate_screw_shank_%d'%i,2.0,5.2,[x,y,-39.8],'Z')
    cyl('plate_screw_head_%d'%i,3.8,1.2,[x,y,-41.0],'Z')

# ---------------- yaw cartridge: 608ZZ pair straight in the torso boss ----------------
# Stack, inserted from the open bottom before the plate goes on:
# circlip (outer-ring stop) -> lower bearing -> spacer -> upper bearing -> collar
# pocket. The shaft hangs on the D12 collar on the upper inner ring; the lower
# inner ring is a slip fit so the pair is not preloaded by the pulley.
cyl('yaw_snap_bottom',23.4,1.1,[0,0,-11.7]); cyl('yaw_snap_bottom_bore',20.2,1.1,[0,0,-11.7]); cut('yaw_snap_bottom',['yaw_snap_bottom_bore'])
cyl('yaw_bearing_bottom',22,7,[0,0,-10.6]); cyl('yaw_bearing_bottom_bore',8.05,7,[0,0,-10.6]); cut('yaw_bearing_bottom',['yaw_bearing_bottom_bore'])
cyl('yaw_spacer',21.6,7,[0,0,-3.6]); cyl('yaw_spacer_bore',8.4,7,[0,0,-3.6]); cut('yaw_spacer',['yaw_spacer_bore'])
cyl('yaw_bearing_top',22,7,[0,0,3.4]); cyl('yaw_bearing_top_bore',8.05,7,[0,0,3.4]); cut('yaw_bearing_top',['yaw_bearing_top_bore'])
cyl('yaw_collar_top',12,2,[0,0,10.4]); cyl('yaw_collar_top_bore',8.2,2,[0,0,10.4]); cut('yaw_collar_top',['yaw_collar_top_bore'])
# D8 x 49.3 shaft, D6 through bore for the bundle; top end carries the carrier.
# Two diameters: D8 in the 608 bores, D7.6 above them. The upper part runs inside
# the neck bore and ends in the carrier collar; the D6 bore takes the bundle.
cyl('yaw_shaft',8,28.7,[0,0,-16.3]); cyl('yaw_shaft_top',7.6,24.1,[0,0,12.4]); join('yaw_shaft',['yaw_shaft_top'])
cyl('yaw_shaft_bore',6.0,52.8,[0,0,-16.3]); cut('yaw_shaft',['yaw_shaft_bore'])

# ---------------- yaw drive: offset servo, 1:1 belt, hollow shaft pulley ----------------
box('yaw_servo',22.5,22.8,22.8,[-27.25,-11.4,-38.5])
cyl('yaw_servo_pulley',12,3.7,[-16,0,-15.7]); cyl('yaw_servo_pulley_bore',5.0,3.7,[-16,0,-15.7]); cut('yaw_servo_pulley',['yaw_servo_pulley_bore'])
cyl('yaw_shaft_pulley',12,3.7,[0,0,-15.7]); cyl('yaw_shaft_pulley_bore',8.2,3.7,[0,0,-15.7]); cut('yaw_shaft_pulley',['yaw_shaft_pulley_bore'])
cyl('yaw_pulley_set',2.5,7,[0,-6,-13.85],'Y'); cut('yaw_shaft_pulley',['yaw_pulley_set'])
box('yaw_belt_front',16,1.0,3.7,[-16,-7.2,-15.7]); box('yaw_belt_back',16,1.0,3.7,[-16,6.2,-15.7])

# ---------------- fully internal cable route ----------------
# 6 x 28 AWG silicone leads are one 4.0 mm bundle; minimum bend radius 8 mm.
# Route: torso cavity service loop -> hollow yaw shaft (D6) -> neck bore ->
# flexible boot -> head cavity -> PCB bottom-rear connector. No length of it is
# outside the shell. The bundle is a route proxy, not a solved flexible-body
# result: bending, torsion and repeated motion are not analysed.
def pipe_path(name, pts, dia, wall, body, spline=False):
    C.append({'command':'sketch.create3d','params':{'name':name}})
    if spline:
        C.append({'command':'sketch.spline3d','params':{'points':pts}})
        curves=['w1']
    else:
        C.append({'command':'sketch.line3d','params':{'points':pts}})
        curves=[f'w{i+1}' for i in range(len(pts)-1)]
    pr={'path_sketch':name,'path':curves,'diameter':dia,'body_name':body}
    if wall: pr['wall']=wall
    C.append({'command':'solid.pipe','params':pr})

# Flexible boot: open annular silicone sleeve around the neck, closing the gap up
# to the head's underside. It is a slim 0.6 mm sleeve: a D26 cone here read as a
# loudspeaker from the front, so the outer wall only grows to D18.8 before the
# head's skirt takes over. The only soft part, so it is excluded from the rigid
# pose checks.
C.append({'command':'solid.cone','params':{'body_name':'neck_boot','base':[0,0,27.4],'radius':6.9,'top_radius':9.4,'height':3.4,'axis':'Z'}})
C.append({'command':'solid.cone','params':{'radius':6.3,'top_radius':8.8,'base':[0,0,27.4],'height':3.4,'axis':'Z','operation':'cut','targets':['neck_boot']}})
# The proxy stops 2 mm short of the board's connector face; the last bend and the
# connector housing are not modelled. Re-check after the panel drawing arrives.
pipe_path('cable_bundle_path',
          [[14,8,-34],[9,5,-30],[5,2.5,-26],[2,1,-22],[0.3,0.2,-19],
           [0,0,-16.8],[0,0,-4],[0,0,14],[0,0,27],[0,0,36.4],
           [0,-0.6,39.105],[0,-2.286,41.303],[0,-4.744,42.582],[0,-6.4,42.8],[0,-7.6,43.3],[0,-8,44.5],[0,-8,47.0],[2.5,-8,47.8],[5.5,-8,48.4]],
          4.0, 0, 'cable_bundle')

# ---------------- hard stops ----------------
# Over-travel bumpers sit behind the arms. The bracket runs up the arm's rear
# face below the D18 bearing cap, so the bumper can stand proud at y 10..14
# without entering the cap disc (|y| <= 9, z 42..60).

# Interference check includes cable_bundle explicitly; the second check isolates
# cable versus all shells and routing hardware.
B=['head','screen','pcb','screen_bezel','yaw_carrier','pitch_servo','torso','bottom_plate','yaw_servo','yaw_servo_pulley','yaw_shaft_pulley','yaw_belt_front','yaw_belt_back','yaw_snap_bottom','yaw_bearing_bottom','yaw_spacer','yaw_bearing_top','yaw_collar_top','yaw_shaft','pitch_bearing_cap_l','pitch_bearing_cap_r','pitch_bearing_l','pitch_bearing_r','pitch_axle_l','pitch_axle_r','pitch_snap_l','pitch_snap_r','neck_boot','cable_bundle']
C.append({'command':'inspect.interference','params':{'bodies':B}})
C.append({'command':'inspect.interference','params':{'bodies':['cable_bundle','head','torso','bottom_plate','yaw_carrier','yaw_shaft','neck_boot','yaw_bearing_bottom','yaw_bearing_top','yaw_shaft_pulley','yaw_servo','yaw_belt_front','yaw_belt_back']}})
# Connector reservations are checked on their own. A reservation that real parts
# enter is a defect in the reservation or the shell, not noise to be filtered.
C.append({'command':'inspect.interference','params':{'bodies':['usb_keepout','head','screen','pcb','screen_bezel','yaw_carrier','pitch_servo','pitch_bearing_cap_l','pitch_bearing_l','pitch_axle_l','pitch_snap_l','neck_boot','torso','bottom_plate','yaw_shaft','yaw_collar_top']}})
C.append({'command':'inspect.interference','params':{'bodies':['screen_flex_keepout','head','screen','pcb','screen_bezel']}})
# Bezel fasteners on their own: the screw heads sit in the counterbores, so a
# B-rep that fails to validate here would leave the pair unproven rather than
# clear. Kept separate so a single unchecked pair cannot hide in a 31-body run.
C.append({'command':'inspect.interference','params':{'bodies':['screen_bezel','head']+[f'bezel_insert_{i}' for i in range(4)]+[f'bezel_screw_shank_{i}' for i in range(4)]+[f'bezel_screw_head_{i}' for i in range(4)]}})
# Plinth fasteners on their own for the same reason: insert in its pocket, screw
# shank in the plate hole and in the insert bore, head in its counterbore.
C.append({'command':'inspect.interference','params':{'bodies':['bottom_plate','torso']+[f'plate_insert_{i}' for i in range(4)]+[f'plate_screw_shank_{i}' for i in range(4)]+[f'plate_screw_head_{i}' for i in range(4)]}})

payload=json.dumps({'commands':C},ensure_ascii=False,indent=1)
Path('car-bot-rounded-2axis.json').write_text(payload,encoding='utf8')
print('commands',len(C))
