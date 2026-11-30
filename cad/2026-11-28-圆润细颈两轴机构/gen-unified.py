# -*- coding: utf-8 -*-
"""Single-entry generator for the final rounded two-axis mechanism.

Edit this body only. It writes a SolidCraft JSON command stream to
car-bot-rounded-2axis.json. Frame: +Z up, -Y toward the screen, +X right,
origin at head-shell bottom centre. Dimensions are mm.

This is still a geometry/space model, not a print or strength certificate.
Bearings, screws, bearing seats and the screen bezel are modelled as explicit
parts with clearance or press-fit interfaces. The cable route is fully internal:
base cavity -> hollow yaw shaft -> neck guide and flexible boot -> head cavity.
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
box('bottom_slot',56,40,17,[-28,-20,28]); cut('head',['bottom_slot'])
box('screen',45.5,1.5,37.3,[-22.75,-19,32.35])
# Rear screen pads: the display lands on these, not on a tapered cavity wall.
for i,(x,z) in enumerate([(-20,33), (20,33), (-20,68), (20,68)]):
    box('screen_pad_%d'%i,3,1,3,[x-1.5,-17.5,z-1.5])

# ---------------- board tray and four real hole locations ----------------
box('pcb',50,1.6,36,[-25,-14.3,33])
for i,(x,z) in enumerate([(-19,39),(19,39),(-19,63),(19,63)]):
    cyl('pcb_hole_%d'%i,2.2,2,(x,-14.4,z),'Y')
cut('pcb',[f'pcb_hole_{i}' for i in range(4)])
box('pcb_tray',58,2.0,29,[-29,-12.7,40])
box('pcb_rail_l',2,4,29,[-31,-12.7,40]); box('pcb_rail_r',2,4,29,[29,-12.7,40])
for i,(x,z) in enumerate([(-19,39),(19,39),(-19,63),(19,63)]):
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
box('pitch_servo',22.5,12.2,22.8,[-11.25,-5.1,39.6])

# ---------------- yaw carrier: hub, split crossbar, fixed axle posts ----------------
cyl('yaw_carrier',16,3.0,[0,0,24.2]); cyl('yaw_hub_bore',8.2,3.4,[0,0,24],'Z'); cut('yaw_carrier',['yaw_hub_bore'])
box('crossbar_l',15.5,2.4,2,[-22,-1.2,26]); box('crossbar_r',15.5,2.4,2,[6.5,-1.2,26])
# The posts are now only fixed axle supports; their outboard faces stop 0.6 mm
# short of the rotating head housing. No bearing seat or snap groove remains.
# Post depth is 15.6 mm, not 16: the front face stops at y -7.6 so the USB-C
# overmold (y -14.65..-8.15) passes the fixed left post with 0.55 mm to spare.
box('post_l',6.4,15.6,32.5,[-28,-7.6,24]); box('post_r',6.4,15.6,32.5,[21.6,-7.6,24])
join('yaw_carrier',['crossbar_l','crossbar_r','post_l','post_r'])
for side,x in (('l',-28),('r',21.6)):
    # 6.0 H7 location fit for the pin's outboard end; 6.4 left radial play that
    # nothing else constrains. Axial retention of the pin is still open: the
    # model has no shoulder head and no retaining washer on it.
    cyl('post_axle_hole_%s'%side,6.0,6.4,[x,0,51],'X')
cut('yaw_carrier',['post_axle_hole_l','post_axle_hole_r'])
# Side cheeks clamp the pitch servo body; they stop below the pitch housings.
box('pitch_mount_l',7.0,12,1.7,[-18.25,-6,39.6]); box('pitch_mount_r',7.0,12,1.7,[11.25,-6,39.6])
join('yaw_carrier',['pitch_mount_l','pitch_mount_r'])
# M3 set screw in the yaw hub, entered from the front.
cyl('yaw_hub_set',2.5,8,[0,-9,25.6],'Y'); cut('yaw_carrier',['yaw_hub_set'])
# Below the axle support the posts narrow to a 2.4 mm web: the head, screen and
# board swing to y ~ -9/+9 at +/-25 deg and must clear it.
for side,x in (('l',-28),('r',21.6)):
    box('post_relief_front_%s'%side,6.8,6.8,20.2,[x,-8,24])
    box('post_relief_back_%s'%side,6.8,6.8,20.2,[x,1.2,24])
cut('yaw_carrier',[f'post_relief_{f}_{s}' for s in ('l','r') for f in ('front','back')])

# ---------------- pitch bearing hardware: internal 686ZZ, caps, axles, collars ----------------
# Outer rings are in the head; caps close the outboard side from inside the head.
cyl('pitch_bearing_cap_l',18,2,[-21,0,51],'X'); cyl('pitch_bearing_cap_l_bore',6.4,2,[-21,0,51],'X'); cut('pitch_bearing_cap_l',['pitch_bearing_cap_l_bore'])
cyl('pitch_bearing_cap_r',18,2,[19,0,51],'X'); cyl('pitch_bearing_cap_r_bore',6.4,2,[19,0,51],'X'); cut('pitch_bearing_cap_r',['pitch_bearing_cap_r_bore'])
cyl('pitch_bearing_l',13,5,[-19,0,51],'X'); cyl('pitch_bearing_l_bore',6.05,5,[-19,0,51],'X'); cut('pitch_bearing_l',['pitch_bearing_l_bore'])
cyl('pitch_bearing_r',13,5,[14,0,51],'X'); cyl('pitch_bearing_r_bore',6.05,5,[14,0,51],'X'); cut('pitch_bearing_r',['pitch_bearing_r_bore'])
cyl('pitch_axle_l',5.98,15,[-28,0,51],'X'); cyl('pitch_axle_r',5.98,15,[13,0,51],'X')
cyl('pitch_collar_l',8,1,[-14,0,51],'X'); cyl('pitch_collar_l_bore',6.0,1,[-14,0,51],'X'); cut('pitch_collar_l',['pitch_collar_l_bore'])
cyl('pitch_collar_r',8,1,[13,0,51],'X'); cyl('pitch_collar_r_bore',6.0,1,[13,0,51],'X'); cut('pitch_collar_r',['pitch_collar_r_bore'])
# Internal circlip, ID 12.6 so it actually bears on the 13 mm outer ring face;
# at 13.2 it cleared the ring by 0.1 mm and retained nothing.
cyl('pitch_snap_l',14.8,0.6,[-14,0,51],'X'); cyl('pitch_snap_l_bore',12.6,0.6,[-14,0,51],'X'); cut('pitch_snap_l',['pitch_snap_l_bore'])
cyl('pitch_snap_r',14.8,0.6,[13.4,0,51],'X'); cyl('pitch_snap_r_bore',12.6,0.6,[13.4,0,51],'X'); cut('pitch_snap_r',['pitch_snap_r_bore'])
# ---------------- base + upright: fixed housing, open bottom ----------------
box('base',70,54,30,[-35,-27,-38])
fillet('base',[[35,27,-23],[-35,27,-23],[35,-27,-23],[-35,-27,-23]],12)
box('base_cavity',65,49,25,[-32.5,-24.5,-35.5]); cut('base',['base_cavity'])
box('base_bottom_open',65,49,4,[-32.5,-24.5,-38.5]); cut('base',['base_bottom_open'])
box('upright',30,30,30,[-15,-15,-8])
fillet('upright',[[15,15,8.5],[-15,15,8.5],[15,-15,8.5],[-15,-15,8.5]],6)
join('base',['upright'])
# Central bore accepts the yaw bearing cartridge; 1.9 mm wall remains in the neck.
# There is no side cable port: the harness goes up through the hollow shaft.
cyl('yaw_housing_bore',25.2,34,[0,0,-12],'Z'); cut('base',['yaw_housing_bore'])
cyl('yaw_flange_seat',30.2,2.2,[0,0,-6.1],'Z'); cut('base',['yaw_flange_seat'])
cyl('yaw_bottom_cap_seat',30.2,2.2,[0,0,-8.1],'Z'); cut('base',['yaw_bottom_cap_seat'])
# Internal clearance for the two yaw pulleys and belt; the top skin stays closed.
box('yaw_pulley_clearance',40,22,3.8,[-30,-11,-12.8]); cut('base',['yaw_pulley_clearance'])
# Four cover bosses, kept inside the cavity corners.
for i,(x,y) in enumerate([(-28,-21),(28,-21),(-28,21),(28,21)]):
    cyl('cover_boss_%d'%i,5,8,[x,y,-35.5],'Z')
join('base',[f'cover_boss_{i}' for i in range(4)])
for i,(x,y) in enumerate([(-28,-21),(28,-21),(-28,21),(28,21)]):
    cyl('cover_pilot_%d'%i,1.6,6,[x,y,-35.5],'Z')
cut('base',[f'cover_pilot_{i}' for i in range(4)])

# ---------------- yaw bearing cartridge: 608ZZ pair, shaft, caps ----------------
# Housing OD25, bore Ø22.1; 608ZZ 8x22x7. Bottom flange carries the lower cap.
cyl('yaw_housing',25,26,[0,0,-4]); cyl('yaw_housing_bore_tool',22.1,26,[0,0,-4]); cut('yaw_housing',['yaw_housing_bore_tool'])
cyl('yaw_housing_flange',30,2,[0,0,-6]); join('yaw_housing',['yaw_housing_flange'])
cyl('yaw_flange_bore',22.1,8,[0,0,-6]); cut('yaw_housing',['yaw_flange_bore'])
# 608ZZ over a printed D8 shaft. Bore 8.05 is the slip fit the printed shaft can
# actually hold after sanding to 8.00; the 8.2 it used to be left 0.1 mm of
# radial play on the driven yaw axis.
cyl('yaw_bearing_bottom',22,7,[0,0,-4]); cyl('yaw_bearing_bottom_bore',8.05,7,[0,0,-4]); cut('yaw_bearing_bottom',['yaw_bearing_bottom_bore'])
cyl('yaw_bearing_top',22,7,[0,0,11]); cyl('yaw_bearing_top_bore',8.05,7,[0,0,11]); cut('yaw_bearing_top',['yaw_bearing_top_bore'])
# Spacers ride the rotating shaft inside the D22.1 bearing seat. At D22 they
# were line-to-line with the seat wall and dragged; 21.6 leaves 0.25 mm radial.
cyl('yaw_spacer',21.6,8,[0,0,3]); cyl('yaw_spacer_bore',8.4,8,[0,0,3]); cut('yaw_spacer',['yaw_spacer_bore'])
cyl('yaw_top_spacer',21.6,2,[0,0,18]); cyl('yaw_top_spacer_bore',8.4,2,[0,0,18]); cut('yaw_top_spacer',['yaw_top_spacer_bore'])
# Hollow yaw shaft: Ø6 through-bore carries the 4.0 mm cable bundle from the
# base cavity to the neck. It extends below the pulley so the bundle exits
# inside the base cavity, never through an outer wall.
cyl('yaw_shaft',8,48,[0,0,-18]); cyl('yaw_shaft_bore',6.0,48,[0,0,-18]); cut('yaw_shaft',['yaw_shaft_bore'])
# 0.3 mm top lead-in relief: the PCB lower rear corner sweeps past the shaft
# top at +25 deg. This is a shaft feature, not a board or bezel size change.
cyl('yaw_shaft_top_relief_outer',8.2,0.8,[0,0,29.2],'Z')
cyl('yaw_shaft_top_relief_inner',7.4,0.8,[0,0,29.2],'Z')
cut('yaw_shaft_top_relief_outer',['yaw_shaft_top_relief_inner'])
cut('yaw_shaft',['yaw_shaft_top_relief_outer'])
cyl('yaw_shaft_collar',12,2,[0,0,20]); cyl('yaw_shaft_collar_bore',8.2,2,[0,0,20]); cut('yaw_shaft_collar',['yaw_shaft_collar_bore'])
# Bottom cap sits below the flange; its screws go up into the flange.
cyl('yaw_cap_bottom',30,2,[0,0,-8]); cyl('yaw_cap_bottom_bore',8.5,2,[0,0,-8])
for i,(x,y) in enumerate([(-8.5,-8.5),(8.5,-8.5),(-8.5,8.5),(8.5,8.5)]):
    cyl('yaw_cap_bottom_hole_%d'%i,2.4,2,[x,y,-8],'Z')
cut('yaw_cap_bottom',['yaw_cap_bottom_bore']+[f'yaw_cap_bottom_hole_{i}' for i in range(4)])
# Top cap overhangs the square neck and screws into its four corners.
cyl('yaw_cap_top',34,2,[0,0,22]); cyl('yaw_cap_top_bore',8.5,2,[0,0,22])
for i,(x,y) in enumerate([(-11.5,-11.5),(11.5,-11.5),(-11.5,11.5),(11.5,11.5)]):
    cyl('yaw_cap_top_hole_%d'%i,2.4,2,[x,y,22],'Z')
    cyl('yaw_cap_top_cb_%d'%i,4.3,1.2,[x,y,22],'Z')
cut('yaw_cap_top',['yaw_cap_top_bore']+[f'yaw_cap_top_hole_{i}' for i in range(4)]+[f'yaw_cap_top_cb_{i}' for i in range(4)])
for i,(x,y) in enumerate([(-11.5,-11.5),(11.5,-11.5),(-11.5,11.5),(11.5,11.5)]):
    cyl('yaw_top_pilot_%d'%i,1.6,6,[x,y,22],'Z')
cut('base',[f'yaw_top_pilot_{i}' for i in range(4)])
for i,(x,y) in enumerate([(-8.5,-8.5),(8.5,-8.5),(-8.5,8.5),(8.5,8.5)]):
    cyl('yaw_bottom_pilot_%d'%i,1.6,2,[x,y,-6],'Z')
cut('yaw_housing',[f'yaw_bottom_pilot_{i}' for i in range(4)])

# ---------------- yaw drive: offset servo, belt, hollow shaft pulley ----------------
# The servo is moved off the yaw axis so the hollow shaft is open all the way
# into the base cavity. A 1:1 belt around two Ø12 pulleys drives the shaft.
box('yaw_servo',22.5,22.8,22.8,[-32.5,-11.4,-35.5])
cyl('yaw_servo_pulley',12,3.7,[-21.25,0,-12.7]); cyl('yaw_servo_pulley_bore',5.0,3.7,[-21.25,0,-12.7]); cut('yaw_servo_pulley',['yaw_servo_pulley_bore'])
cyl('yaw_shaft_pulley',12,3.7,[0,0,-12.7]); cyl('yaw_shaft_pulley_bore',8.2,3.7,[0,0,-12.7]); cut('yaw_shaft_pulley',['yaw_shaft_pulley_bore'])
cyl('yaw_pulley_set',2.5,7,[0,-6,-12.7],'Y'); cut('yaw_shaft_pulley',['yaw_pulley_set'])
box('yaw_belt_front',21.25,1.0,3.7,[-21.25,-7.2,-12.7]); box('yaw_belt_back',21.25,1.0,3.7,[-21.25,6.2,-12.7])

box('base_cover',65,49,2.5,[-32.5,-24.5,-38])
for i,(x,y) in enumerate([(-28,-21),(28,-21),(-28,21),(28,21)]):
    cyl('cover_hole_%d'%i,2.4,3,[x,y,-38.2],'Z')
    cyl('cover_cb_%d'%i,4.3,1.2,[x,y,-38.2],'Z')
cut('base_cover',[f'cover_hole_{i}' for i in range(4)]+[f'cover_cb_{i}' for i in range(4)])
# M2 heat-set inserts in the four base corner bosses, and M2 x 8 screws.
for i,(x,y) in enumerate([(-28,-21),(28,-21),(-28,21),(28,21)]):
    cyl('cover_insert_pocket_%d'%i,3.2,4,[x,y,-35.5],'Z')
cut('base',[f'cover_insert_pocket_{i}' for i in range(4)])
for i,(x,y) in enumerate([(-28,-21),(28,-21),(-28,21),(28,21)]):
    cyl('cover_insert_%d'%i,3.15,4,[x,y,-35.5],'Z')
    cyl('cover_insert_bore_%d'%i,2.2,4,[x,y,-35.5],'Z')
    cut('cover_insert_%d'%i,[f'cover_insert_bore_{i}'])
for i,(x,y) in enumerate([(-28,-21),(28,-21),(-28,21),(28,21)]):
    # M2 x 5.4 stops 0.1 mm short of the insert pocket bottom in the base.
    cyl('cover_screw_shank_%d'%i,2.0,5.4,[x,y,-37.0],'Z')
    cyl('cover_screw_head_%d'%i,3.8,1.2,[x,y,-38.2],'Z')

# ---------------- fully internal cable route ----------------
# 6 x 28 AWG silicone leads are one 4.0 mm bundle; minimum bend radius 8 mm.
# Route: base service loop -> hollow yaw shaft (Ø6) -> neck guide (Ø4.5 bore)
# -> flexible neck boot -> head cavity -> PCB bottom-rear connector. The boot is
# a flexible sealing sleeve (shown at zero pitch); it hides the bend at the
# head/neck gap. The bundle is a route proxy, not a solved flexible-body result.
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

# Thin fixed neck guide above the hollow shaft. It keeps the bundle centred at
# the head/neck gap without blocking the screen's bottom edge at full pitch.
cyl('neck_guide',8,4,[0,0,30]); cyl('neck_guide_bore',4.5,4,[0,0,30]); cut('neck_guide',['neck_guide_bore'])
join('yaw_carrier',['neck_guide'])
# Flexible neck boot: outer and inner cone frusta leave an open annular sleeve.
# It closes the rear sightline into the head/neck gap without touching the cable.
C.append({'command':'solid.cone','params':{'body_name':'neck_boot','base':[0,0,34.2],'radius':10.5,'top_radius':15,'height':5.2,'axis':'Z'}})
C.append({'command':'solid.cone','params':{'radius':9.7,'top_radius':14.2,'base':[0,0,34.2],'height':5.2,'axis':'Z','operation':'cut','targets':['neck_boot']}})
# Trim the boot's front sector so it stays behind the PCB back face.
box('neck_boot_trim',60,20,20,[-30,-32.6,30]); cut('neck_boot',['neck_boot_trim'])
pipe_path('cable_bundle_path',
          [[14,8,-32],[8,4,-29],[3,1,-25],[0,0,-21],[0,0,-18],
           [0,0,0],[0,0,20],[0,0,30],[0,0,35.5],[0,-2,36.2],
           [2,-5,37],[5,-7.5,38],[7,-8,39.2],[8,-8,40.5],[8,-8,43]],
          4.0, 0, 'cable_bundle')

# Explicitly include the cable in both the moving-shell check and a dedicated
# shell-route check; omitting it would allow an exposed route to pass unnoticed.

# ---------------- hard stops ----------------
box('stop_upper_l',3,4,6,[-22,10,40]); box('stop_upper_r',3,4,6,[19,10,40])
# Bumper mounts belong to the yaw carrier; the bumpers stay separate for replacement.
box('stop_mount_l',3,4,2,[-22,10,46]); box('stop_mount_r',3,4,2,[19,10,46])
join('yaw_carrier',['stop_mount_l','stop_mount_r'])

# Interference check includes cable_bundle explicitly; the second check isolates
# cable versus all shells and routing hardware.
B=['head','screen','pcb','screen_bezel','yaw_carrier','pitch_servo','base','base_cover','yaw_servo','yaw_cap_top','yaw_cap_bottom','yaw_housing','yaw_shaft','pitch_bearing_cap_l','pitch_bearing_cap_r','pitch_bearing_l','pitch_bearing_r','pitch_axle_l','pitch_axle_r','pitch_collar_l','pitch_collar_r','pitch_snap_l','pitch_snap_r','stop_upper_l','stop_upper_r','neck_boot','cable_bundle']
C.append({'command':'inspect.interference','params':{'bodies':B}})
C.append({'command':'inspect.interference','params':{'bodies':['cable_bundle','head','base','yaw_carrier','yaw_shaft','yaw_housing','yaw_cap_top','yaw_cap_bottom','neck_boot']}})
# Connector reservations are checked on their own. A reservation that real parts
# enter is a defect in the reservation or the shell, not noise to be filtered.
C.append({'command':'inspect.interference','params':{'bodies':['usb_keepout','head','screen','pcb','screen_bezel','yaw_carrier','pitch_servo','pitch_bearing_cap_l','pitch_bearing_l','pitch_axle_l','pitch_collar_l','pitch_snap_l','neck_boot','base','base_cover','yaw_shaft','yaw_housing']}})
C.append({'command':'inspect.interference','params':{'bodies':['screen_flex_keepout','head','screen','pcb','screen_bezel']}})
# Bezel fasteners on their own: the screw heads sit in the counterbores, so a
# B-rep that fails to validate here would leave the pair unproven rather than
# clear. Kept separate so a single unchecked pair cannot hide in a 27-body run.
C.append({'command':'inspect.interference','params':{'bodies':['screen_bezel','head']+[f'bezel_insert_{i}' for i in range(4)]+[f'bezel_screw_shank_{i}' for i in range(4)]+[f'bezel_screw_head_{i}' for i in range(4)]}})
payload=json.dumps({'commands':C},ensure_ascii=False,indent=1)
Path('car-bot-rounded-2axis.json').write_text(payload,encoding='utf8')
print('commands',len(C))
