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
box('usb_keepout',10,7,8,[-30,-12.3,42])
box('servo_connector_keepout',6,4,8,[17,-12.3,28])
box('screen_flex_keepout',8,5,12,[17,-19,28])

# ---------------- screen bezel: real removable frame, screws, gasket gap ----------------
# Outer 54 x 44, opening 44.3 x 36.1, 2.5 thick. The 0.6 mm lip sits in front of
# the screen border with a 0.1 mm modeled gap for a 0.4 mm foam gasket; no press fit.
box('screen_bezel',54,2.5,44,[-27,-21.6,29])
box('bezel_opening',44.3,6,36.1,[-22.15,-23,32.95]); cut('screen_bezel',['bezel_opening'])
box('bezel_flex_notch',9,4,4.5,[15,-23,29]); cut('screen_bezel',['bezel_flex_notch'])
for i,(x,z) in enumerate([(-25.5,31),(25.5,31),(-25.5,71),(25.5,71)]):
    cyl('bezel_screw_%d'%i,2.4,5,(x,-22.6,z),'Y')
for i,(x,z) in enumerate([(-25.5,31),(25.5,31),(-25.5,71),(25.5,71)]):
    cyl('bezel_cb_%d'%i,3.8,1.3,(x,-21.6,z),'Y')
cut('screen_bezel',[f'bezel_screw_{i}' for i in range(4)]+[f'bezel_cb_{i}' for i in range(4)])
# Four M2 self-tapping bosses behind the bezel, outside the display outline.
for i,(x,z) in enumerate([(-25.5,31),(25.5,31),(-25.5,71),(25.5,71)]):
    cyl('bezel_boss_%d'%i,4.0,6.5,(x,-18.5,z),'Y')
join('head',[f'bezel_boss_{i}' for i in range(4)])
for i,(x,z) in enumerate([(-25.5,31),(25.5,31),(-25.5,71),(25.5,71)]):
    cyl('bezel_pilot_%d'%i,1.6,6,(x,-18.5,z),'Y')
cut('head',[f'bezel_pilot_{i}' for i in range(4)])
# Flex leaves the display at its lower edge and passes behind the bezel.
box('head_flex_exit',9,8,5,[15,-21,28.2]); cut('head',['head_flex_exit'])

# ---------------- pitch yoke: inboard hubs, vertical support ribs, servo horn ----------------
box('pitch_hub_l',5.7,14,12,[-17.7,-7,45]); box('pitch_hub_r',5.7,14,12,[12,-7,45])
box('pitch_pillar_l',4,4,16.5,[-17,-2,57]); box('pitch_pillar_r',4,4,16.5,[13,-2,57])
join('head',['pitch_hub_l','pitch_hub_r','pitch_pillar_l','pitch_pillar_r'])
# 6.2 mm bores for the two Ø6 stubs; M3 set screws enter from below.
cyl('hub_bore_l',6.2,6.6,[-18.2,0,51],'X'); cyl('hub_bore_r',6.2,6.6,[11.6,0,51],'X')
cut('head',['hub_bore_l','hub_bore_r'])
cyl('hub_set_l',2.5,6.2,[-15,0,45],'Z'); cyl('hub_set_r',2.5,6.2,[15,0,45],'Z')
cut('head',['hub_set_l','hub_set_r'])
for nm,x in (('l',-33),('r',29.3)):
    cyl('axle_wall_hole_%s'%nm,6.4,3.7,[x,0,51],'X')
cut('head',['axle_wall_hole_l','axle_wall_hole_r'])
cyl('horn_bore',6.4,2.4,[11.0,0,51],'X'); cut('head',['horn_bore'])
# Round drive boss on the right hub, 0.15 mm clear of the servo body.
cyl('pitch_horn',7,1.6,[11.4,0,51],'X'); join('head',['pitch_horn'])
cyl('horn_bore2',6.4,2.4,[11.0,0,51],'X'); cut('head',['horn_bore2'])

# ---------------- pitch servo envelope ----------------
box('pitch_servo',22.5,12.2,22.8,[-11.25,-5.1,39.6])

# ---------------- yaw carrier: hub, split crossbar, posts and pitch bearings ----------------
cyl('yaw_carrier',16,3.0,[0,0,24.2]); cyl('yaw_hub_bore',8.2,3.4,[0,0,24],'Z'); cut('yaw_carrier',['yaw_hub_bore'])
box('crossbar_l',15.5,2.4,2,[-22,-1.2,26]); box('crossbar_r',15.5,2.4,2,[6.5,-1.2,26])
box('post_l',10,16,32.5,[-28,-8,24]); box('post_r',10,16,32.5,[18,-8,24])
join('yaw_carrier',['crossbar_l','crossbar_r','post_l','post_r'])
# 686ZZ pockets: Ø13.2 x 5.2 from the outside, Ø6.2 through the post.
cyl('post_pocket_l',13.2,5.2,[-28,0,51],'X'); cyl('post_pocket_r',13.2,5.2,[22.8,0,51],'X')
cyl('post_bore_l',6.2,10,[-28,0,51],'X'); cyl('post_bore_r',6.2,10,[18,0,51],'X')
cut('yaw_carrier',['post_pocket_l','post_pocket_r','post_bore_l','post_bore_r'])
# 0.6 mm snap-ring grooves at the outer face retain each 686ZZ outer ring.
for side,x in (('l',-28),('r',27.4)):
    cyl('snap_groove_%s'%side,14.8,0.6,[x,0,51],'X')
cut('yaw_carrier',['snap_groove_l','snap_groove_r'])
# Side cheeks clamp the pitch servo body; they stop below the pitch hubs.
box('pitch_mount_l',7.0,12,2.7,[-18.25,-6,39.6]); box('pitch_mount_r',7.0,12,2.7,[11.25,-6,39.6])
join('yaw_carrier',['pitch_mount_l','pitch_mount_r'])
# M3 set screw in the yaw hub, entered from the front.
cyl('yaw_hub_set',2.5,8,[0,-9,25.6],'Y'); cut('yaw_carrier',['yaw_hub_set'])
# Below the 686 pocket the posts narrow to a 6 mm central web: the head,
# screen and board swing to y ~ -9/+9 at +/-25 deg and must clear it.
for side,x in (('l',-28),('r',18)):
    box('post_relief_front_%s'%side,10.4,6.8,20.2,[x,-8,24])
    box('post_relief_back_%s'%side,10.4,6.8,20.2,[x,1.2,24])
cut('yaw_carrier',[f'post_relief_{f}_{s}' for s in ('l','r') for f in ('front','back')])

# ---------------- pitch bearing hardware: 686ZZ, two stubs, caps, collars ----------------
cyl('pitch_bearing_l',13,5,[-27.9,0,51],'X'); cyl('pitch_bearing_r',13,5,[22.9,0,51],'X')
cyl('pitch_axle_l',6,23.2,[-35,0,51],'X'); cyl('pitch_axle_r',6,23.2,[11.8,0,51],'X')
cyl('pitch_collar_l',12,4,[-35,0,51],'X'); cyl('pitch_collar_r',12,4,[31,0,51],'X')
cyl('pitch_snap_l',14.8,0.6,[-28,0,51],'X'); cyl('pitch_snap_l_bore',13.2,0.6,[-28,0,51],'X'); cut('pitch_snap_l',['pitch_snap_l_bore'])
cyl('pitch_snap_r',14.8,0.6,[27.4,0,51],'X'); cyl('pitch_snap_r_bore',13.2,0.6,[27.4,0,51],'X'); cut('pitch_snap_r',['pitch_snap_r_bore'])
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
cyl('yaw_bearing_bottom',22,7,[0,0,-4]); cyl('yaw_bearing_top',22,7,[0,0,11])
cyl('yaw_spacer',22,8,[0,0,3]); cyl('yaw_spacer_bore',8.4,8,[0,0,3]); cut('yaw_spacer',['yaw_spacer_bore'])
cyl('yaw_top_spacer',22,4,[0,0,18]); cyl('yaw_top_spacer_bore',8.4,4,[0,0,18]); cut('yaw_top_spacer',['yaw_top_spacer_bore'])
# Hollow yaw shaft: Ø6 through-bore carries the 4.0 mm cable bundle from the
# base cavity to the neck. It extends below the pulley so the bundle exits
# inside the base cavity, never through an outer wall.
cyl('yaw_shaft',8,48,[0,0,-18]); cyl('yaw_shaft_bore',6.0,48,[0,0,-18]); cut('yaw_shaft',['yaw_shaft_bore'])
cyl('yaw_shaft_collar',12,2,[0,0,18]); cyl('yaw_shaft_collar_bore',8.2,2,[0,0,18]); cut('yaw_shaft_collar',['yaw_shaft_collar_bore'])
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
# into the base cavity. A 1:1 belt around two Ø16 pulleys drives the shaft.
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
box('stop_mount_l',3,2.8,6,[-22,7.0,40]); box('stop_mount_r',3,2.8,6,[19,7.0,40])
join('yaw_carrier',['stop_mount_l','stop_mount_r'])

# Interference check includes cable_bundle explicitly; the second check isolates
# cable versus all shells and routing hardware.
B=['head','screen','pcb','screen_bezel','yaw_carrier','pitch_servo','base','base_cover','yaw_servo','yaw_cap_top','yaw_cap_bottom','yaw_housing','yaw_shaft','neck_boot','cable_bundle']
C.append({'command':'inspect.interference','params':{'bodies':B}})
C.append({'command':'inspect.interference','params':{'bodies':['cable_bundle','head','base','yaw_carrier','yaw_shaft','yaw_housing','yaw_cap_top','yaw_cap_bottom','neck_boot']}})
payload=json.dumps({'commands':C},ensure_ascii=False,indent=1)
Path('car-bot-rounded-2axis.json').write_text(payload,encoding='utf8')
print('commands',len(C))
