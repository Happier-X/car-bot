# -*- coding: utf-8 -*-
"""Single-entry generator for the unified rounded two-axis concept.

Edit this body only. It writes a SolidCraft JSON command stream to
car-bot-rounded-2axis.json. This is the only command stream for the project.
Frame: +Z up, -Y toward the screen, +X right, origin at head-shell bottom centre.

This is still a geometry/space model. It now models the intended load paths and
assembly openings explicitly, but it is not a bearing, fastener or print check.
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
# 64 x 40 x 46, outer z 30..76. Bottom opening 52 x 40 lets the 50 mm board in.
box('head',64,40,46,[-32,-20,30])
fillet('head',[[32,20,53],[-32,20,53],[32,-20,53],[-32,-20,53]],11)
fillet('head',[[0,20,76],[0,20,30]],7,True)
box('head_cavity',59,35,41.5,[-29.5,-17.5,32]); cut('head',['head_cavity'])
box('window_tool',47,8,39,[-23.5,-24,31.5]); fillet('window_tool',[[23.5,-24,67.5],[23.5,-24,34.5],[-23.5,-24,67.5],[-23.5,-24,34.5]],3); cut('head',['window_tool'])
box('bottom_slot',52,40,17,[-26,-20,28]); cut('head',['bottom_slot'])
box('screen',45.5,1.5,37.3,[-22.75,-19,32.35])

# ---------------- board tray and four real hole locations ----------------
# Board 50 x 36 at y=-14.3..-12.7; hole pattern uses the supplier board coordinates.
box('pcb',50,1.6,36,[-25,-14.3,33])
for i,(x,z) in enumerate([(-19,39),(19,39),(-19,63),(19,63)]):
    cyl('pcb_hole_%d'%i,2.2,2,(x,-14.4,z),'Y')
cut('pcb',[f'pcb_hole_{i}' for i in range(4)])
# Tray touches the board back face; four bosses sit behind the holes, not through them.
box('pcb_tray',54,2.0,29,[-27,-12.7,40])
box('pcb_rail_l',4,4,29,[-31,-12.7,40]); box('pcb_rail_r',4,4,29,[27,-12.7,40])
for i,(x,z) in enumerate([(-19,39),(19,39),(-19,63),(19,63)]):
    box('pcb_boss_%d'%i,6,3,4,[x-3,-12.7,z-2])
join('head',['pcb_tray','pcb_rail_l','pcb_rail_r','pcb_boss_0','pcb_boss_1','pcb_boss_2','pcb_boss_3'])
# Board/connector keep-outs remain named for later real-part checks.
box('usb_keepout',10,7,8,[-30,-12.3,42])
box('servo_connector_keepout',6,4,8,[17,-12.3,28])
box('screen_flex_keepout',8,5,12,[17,-19,28])

# ---------------- pitch yoke: ears, wall bridges, pivots and servo horn ----------------
# Ears are inside the head cavity and bridged to the side walls, so they are a real part of the head.
box('head_yoke_l',4,8,20,[-28,-4,37]); box('head_yoke_r',4,8,20,[24,-4,37])
box('yoke_bridge_l',6,8,4,[-30.5,-4,37]); box('yoke_bridge_r',6,8,4,[24.5,-4,37])
# Pivot pins pass through the carrier posts; Ø8 pin in Ø8.6 printed bore, 0.3 mm radial clearance.
cyl('pivot_l',8,9,[-28,0,51],'X'); cyl('pivot_r',8,9,[19,0,51],'X')
# Servo output horn sits on the +X face at x=11.25; bridge keeps the post span clear.
box('pitch_horn',6.25,12,3,[11.25,-6,49.5])
box('horn_riser',2.5,12,7.5,[11.25,-6,52.5])
box('horn_bridge',14.75,12,2.5,[11.25,-6,60])
box('ear_riser_r',4,8,6,[24,-4,56])
join('head',['head_yoke_l','head_yoke_r','yoke_bridge_l','yoke_bridge_r','pivot_l','pivot_r','pitch_horn','horn_riser','horn_bridge','ear_riser_r'])

# ---------------- yaw carrier, split crossbar, posts and bearings ----------------
# Hollow Ø8 stem; the crossbar is split so a cable loop can leave the centre.
cyl('yaw_carrier',14,12,[0,0,12]); cyl('yaw_bore',8,14,[0,0,11]); cut('yaw_carrier',['yaw_bore'])
box('crossbar_l',15.5,4,2,[-22,-2,22]); box('crossbar_r',15.5,4,2,[6.5,-2,22])
box('post_l',4,12,33.5,[-22,-6,23]); box('post_r',4,12,33.5,[18,-6,23])
join('yaw_carrier',['crossbar_l','crossbar_r','post_l','post_r'])
# Bearing bores are cut through both posts after the carrier is one body.
cyl('post_bore_l',8.6,6,[-23,0,51],'X'); cyl('post_bore_r',8.6,6,[17,0,51],'X')
cut('yaw_carrier',['post_bore_l','post_bore_r'])
# Relieve the front-lower post corners so the rotating PCB bosses clear them.
box('post_notch_l',4,3.5,16,[-22,-6,28]); box('post_notch_r',4,3.5,16,[18,-6,28])
cut('yaw_carrier',['post_notch_l','post_notch_r'])
# Side cheeks clamp the pitch servo body to the carrier posts; body still shown as its own envelope.
box('pitch_mount_l',7.0,12,3,[-18.25,-6,39.6]); box('pitch_mount_r',7.0,12,3,[11.25,-6,39.6])
join('yaw_carrier',['pitch_mount_l','pitch_mount_r'])

# ---------------- pitch servo envelope ----------------
box('pitch_servo',22.5,12.2,22.8,[-11.25,-5.1,39.6])

# ---------------- base + upright: one fixed housing, open bottom ----------------
box('base',70,54,30,[-35,-27,-38])
fillet('base',[[35,27,-23],[-35,27,-23],[35,-27,-23],[-35,-27,-23]],12)
box('base_cavity',65,49,25,[-32.5,-24.5,-35.5]); cut('base',['base_cavity'])
# Open the bottom for inserting the yaw servo and its lead; a separate cover closes it.
box('base_bottom_open',65,49,4,[-32.5,-24.5,-38.5]); cut('base',['base_bottom_open'])
cyl('base_shaft_bore',13,5,[0,0,-11]); cut('base',['base_shaft_bore'])
# Off-axis cable grommet: cable must not be routed through the servo shaft.
cyl('base_cable_grommet',6,6,[20,0,-12]); cut('base',['base_cable_grommet'])
box('upright',30,30,30,[-15,-15,-8])
fillet('upright',[[15,15,8.5],[-15,15,8.5],[15,-15,8.5],[-15,-15,8.5]],6)
box('upright_cavity',25,25,25,[-12.5,-12.5,-5.5])
fillet('upright_cavity',[[12.5,12.5,8.5],[-12.5,12.5,8.5],[12.5,-12.5,8.5],[-12.5,-12.5,8.5]],3.5); cut('upright',['upright_cavity'])
cyl('upright_shaft_bore',13,5,[0,0,-9]); cut('upright',['upright_shaft_bore'])
# 0.2 mm radial clearance around the Ø14 stem.
cyl('yaw_seat',14.4,5,[0,0,17]); cut('upright',['yaw_seat'])
join('base',['upright'])
# Separate bottom cover carries the servo cradle, so the servo and cover go in together.
box('base_cover',65,49,2.5,[-32.5,-24.5,-38])
box('servo_rail_l',4,22.8,3,[-15.5,-11.4,-34]); box('servo_rail_r',4,22.8,3,[11.5,-11.4,-34])
box('servo_rail_f',31,3,3,[-15.5,-14.4,-34]); box('servo_rail_b',31,3,3,[-15.5,11.4,-34])
for i,(x,y) in enumerate([(-15.5,-12.4),(-15.5,10.4),(13.5,-12.4),(13.5,10.4)]):
    box('servo_leg_%d'%i,2,2,2.5,[x,y,-36])
join('base_cover',['servo_rail_l','servo_rail_r','servo_rail_f','servo_rail_b','servo_leg_0','servo_leg_1','servo_leg_2','servo_leg_3'])

# ---------------- yaw servo, output boss, shaft and coupler ----------------
box('yaw_servo',22.5,22.8,22.8,[-11.25,-11.4,-34])
cyl('yaw_servo_boss',12,4,[0,0,-11.5]); join('yaw_servo',['yaw_servo_boss'])
cyl('yaw_shaft',6,19.5,[0,0,-7.5])
cyl('yaw_coupler',7.8,8,[0,0,11]); join('yaw_coupler',['yaw_shaft'])

# Rear service bay keep-out inside base; not a selected connector.
box('base_wiring_bay',55,12,12,[-27.5,6,-32])

# ---------------- hard stops ----------------
box('stop_upper_l',3,4,6,[-22,12.5,40]); box('stop_upper_r',3,4,6,[19,12.5,40])
box('stop_lower_l',3,4,4,[-22,-21.4,28]); box('stop_lower_r',3,4,4,[19,-21.4,28])

B=['head','screen','pcb','yaw_carrier','pitch_servo','base','base_cover','yaw_servo','yaw_coupler','stop_upper_l','stop_upper_r','stop_lower_l','stop_lower_r']
C.append({'command':'inspect.interference','params':{'bodies':B}})
payload=json.dumps({'commands':C},ensure_ascii=False,indent=1)
Path('car-bot-rounded-2axis.json').write_text(payload,encoding='utf8')
print('commands',len(C))
