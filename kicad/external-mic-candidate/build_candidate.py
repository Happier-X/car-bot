import json
from pathlib import Path
from shutil import copyfile, copytree
from uuid import NAMESPACE_URL, uuid5

import pcbnew as pcb

HERE = Path(__file__).resolve().parent
BASE = HERE.parent / 'car-bot-main'
MAIN = HERE / 'car-bot-main-external-mic'
MIC = HERE / 'car-bot-mic-module'
LIB = Path('C:/Program Files/KiCad/10.0/share/kicad/footprints')
VERT = 'Connector_JST:JST_GH_BM06B-GHS-TBT_1x06-1MP_P1.25mm_Vertical'
SIDE = 'Connector_JST:JST_GH_SM06B-GHS-TB_1x06-1MP_P1.25mm_Horizontal'
SENSOR = 'Sensor_Audio:InvenSense_ICS-43434-6_3.5x2.65mm'
CAP = 'Capacitor_SMD:C_0402_1005Metric'
RES = 'Resistor_SMD:R_0402_1005Metric'


def uid(*parts):
    return str(uuid5(NAMESPACE_URL, 'car-bot/external-mic/' + '/'.join(parts)))


def pins(*nets):
    return {str(index): net for index, net in enumerate(nets, 1)}


def connector(data):
    return pins('+3V3', data, 'GND', 'MIC_WS', 'GND', 'MIC_SCK')


def footprint_name(item):
    return str(item.GetFPID().GetLibItemName()) or 'TestPoint_Touch'


MAIN_JACKS = [(ref, 'BM06B-GHS-TBT(LF)(SN)(N)', VERT, connector(data), 'C485353')
              for ref, data in [('J6', 'MIC1_SD'), ('J7', 'MIC2_SD')]]
MODULE = [
    ('J1', 'SM06B-GHS-TB(LF)(SN)', SIDE, connector('MIC_SD'), 'C133065'),
    ('MK1', 'ICS-43434', SENSOR, pins('MIC_WS', 'GND', 'GND', 'MIC_SCK', '+3V3', 'MIC_SD'), 'C5656610'),
    ('C1', '100nF', CAP, pins('+3V3', 'GND'), 'C1525'),
    ('R1', '100k', RES, pins('MIC_SD', 'GND'), 'C25741'),
    ('H1', '2.2mm NPTH', 'MountingHole:MountingHole_2.2mm_M2', {}, ''),
    ('H2', '2.2mm NPTH', 'MountingHole:MountingHole_2.2mm_M2', {}, ''),
    ('#FLG01', 'VDD from harness', '', pins('+3V3'), ''),
    ('#FLG02', 'GND from harness', '', pins('GND'), ''),
]


def main_rows(board):
    rows = MAIN_JACKS.copy()
    for item in board.GetFootprints():
        ref = item.GetReference()
        if ref in ('MK1', 'MK2'):
            continue
        nets = {pad.GetNumber(): pad.GetNetname() for pad in item.Pads() if pad.GetNumber()}
        rows.append((ref, item.GetValue(), 'MainFootprints:' + footprint_name(item), nets, item.GetFieldsText().get('LCSC Part', '')))
    return rows


def write(path, lines):
    path.write_text(chr(10).join(lines) + chr(10), encoding='utf-8')


def schematic(project, rows, coords, notes, module):
    root = uid(project.name)
    prefix = 'MicSymbols' if module else 'MainSymbols'
    library, symbols, wires = {}, [], []
    font = '(effects (font (size 1.016 1.016)))'
    hidden = '(effects (font (size 1.016 1.016)) (hide yes))'
    q = json.dumps
    for ref, value, footprint, nets, lcsc in rows:
        x, y = coords[ref]
        name = ref.replace('#', '')
        placed = 'no' if ref.startswith('#') else 'yes'
        in_bom = 'no' if ref in ('H1', 'H2', 'TP1') else placed
        order = sorted(nets, key=lambda pin: (not pin.isdigit(), int(pin) if pin.isdigit() else pin))
        count = (len(order) + 1) // 2 if len(order) > 10 else len(order)
        height = max(1.27, 2.54 * (count - 1) + 1.27)
        definitions, instance_pins = [], []
        for index, pin in enumerate(order):
            left = index < count
            dy = 2.54 * (index if left else index - count)
            dx, angle = (-12.7, 0) if left else (12.7, 180)
            net = nets[pin]
            pin_name, kind = '~', 'passive'
            if ref in ('J6', 'J7') or (module and ref == 'J1'):
                pin_name = ['VDD', 'SD', 'GND', 'WS', 'GND', 'SCK'][int(pin) - 1]
            elif module and ref == 'MK1':
                pin_name, kind = [('WS','input'), ('LR','input'), ('GND','power_in'), ('SCK','input'), ('VDD','power_in'), ('SD','tri_state')][int(pin) - 1]
            elif placed == 'no':
                kind = 'power_out'
            definitions.append(f'(pin {kind} line (at {dx} {-dy:.3f} {angle}) (length 2.54) (name {q(pin_name)} {font}) (number {q(pin)} {font}))')
            instance_pins.append(f'(pin {q(pin)} (uuid {uid(project.name, ref, pin)}))')
            px, py = x + dx, y + dy
            end = px + (-7.62 if left else 7.62)
            if net:
                wires.append(f'(wire (pts (xy {px:.3f} {py:.3f}) (xy {end:.3f} {py:.3f})) (stroke (width 0) (type default)) (uuid {uid(project.name, ref, pin, "wire")}))')
                wires.append(f'(global_label {q(net)} (shape passive) (at {end:.3f} {py:.3f} {180 if left else 0}) (effects (font (size 1.016 1.016)) (justify {"right" if left else "left"})) (uuid {uid(project.name, ref, pin, "label")}))')
            else:
                wires.append(f'(no_connect (at {px:.3f} {py:.3f}) (uuid {uid(project.name, ref, pin, "NC")}))')
        rectangle = f'(symbol "{name}_0_1" (rectangle (start -10.16 1.27) (end 10.16 {-height:.3f}) (stroke (width 0.254) (type default)) (fill (type background))))'
        library[name] = f'(pin_names (offset 0.508)) (in_bom {in_bom}) (on_board {placed}) (property "Reference" {q(ref)} (at 0 0 0) {font}) (property "Value" {q(value)} (at 0 0 0) {font}) {rectangle} (symbol "{name}_1_1" {" ".join(definitions)}))'
        fields = [("Reference", ref, y - 6.35, font), ("Value", value, y - 3.81, font),
                  ("Footprint", footprint, y, hidden), ("LCSC Part", lcsc, y, hidden)]
        properties = ' '.join(f'(property {q(key)} {q(val)} (at {x:.3f} {pos:.3f} 0) {style})' for key, val, pos, style in fields if val or key != 'LCSC Part')
        symbols.append(f'(symbol (lib_id {q(prefix + ":" + name)}) (at {x:.3f} {y:.3f} 0) (unit 1) (in_bom {in_bom}) (on_board {placed}) (dnp no) (uuid {uid(project.name, ref)}) {properties} {" ".join(instance_pins)} (instances (project {q(project.name)} (path "/{root}" (reference {q(ref)}) (unit 1)))))')
    texts = [f'(text {q(line)} (at 25.4 {20.32+index*5.08:.2f} 0) (effects (font (size 1.524 1.524)) (justify left)) (uuid {uid(project.name, "note", str(index))}))' for index, line in enumerate(notes)]
    paper = 'A4' if module else 'A2'
    write(project.with_suffix('.kicad_sch'), [f'(kicad_sch (version 20250114) (generator "eeschema") (uuid {root}) (paper "{paper}")',
        f'(title_block (title {q(project.name)}) (rev "CANDIDATE"))', '(lib_symbols',
        *(f'(symbol "{prefix}:{name}" {tail}' for name, tail in library.items()), ')',
        *wires, *texts, *symbols, '(sheet_instances (path "/" (page "1")))', ')'])
    write(HERE / (prefix + '.kicad_sym'), ['(kicad_symbol_lib (version 20231120) (generator "kicad_symbol_editor")',
          *(f'(symbol "{name}" {tail}' for name, tail in library.items()), ')'])


def define_circuits():
    board = pcb.LoadBoard(str(BASE.with_suffix('.kicad_pcb')))
    rows = main_rows(board)
    groups = [['U1','U3','U4','U7','U8'], ['U2','U5','U6','J1','J2','J3'],
              ['J4','J5','J6','J7','SW1','SW2','TP1','L1'], ['C0','C1','C2','C3','C4','C5','C6','C7','C8','C9'],
              ['C10','C11','C12','C13','R1','R2','R3','R4','R5','R6','R7']]
    coords = {}
    sizes = {ref: len(nets) for ref, value, footprint, nets, lcsc in rows}
    for col, group in enumerate(groups):
        y = 50.8
        for ref in group:
            coords[ref] = (63.5 + col * 109.22, y)
            count = sizes[ref]
            y += 22.86 + 2.54 * ((count + 1) // 2 - 1 if count > 10 else count - 1)
    assert set(coords) == set(sizes)
    schematic(MAIN, rows, coords, ['Connectivity reference reconstructed from the current KiCad PCB.',
        'J6: physical left / MIC1_SD. J7: physical right / MIC2_SD. Both mics select the I2S left slot.',
        'Supply and clocks are shared. Data nets remain separate. Harnesses wire pins 1-6 straight through.'], False)
    schematic(MIC, MODULE, {'J1': (58.42,50.8), 'MK1': (160.02,50.8), 'C1': (160.02,93.98),
        'R1': (160.02,121.92), '#FLG01': (58.42,93.98), '#FLG02': (58.42,121.92), 'H1': (58.42,149.86), 'H2': (160.02,149.86)},
        ['One identical PCB on each side. Harnesses wire pins 1-6 straight through.',
         'Both mics select the I2S left slot. PCB back and sound port face the front of the enclosure.',
         'ICS-43434: 0.50 mm PCB sound port, 100 nF VDD bypass, 100 kOhm SD pull-down.'], True)
    write(HERE / 'sym-lib-table', ['(sym_lib_table', '(version 7)',
        *(f'(lib (name "{name}") (type "KiCad") (uri "{chr(36)}{{KIPRJMOD}}/{name}.kicad_sym") (options "") (descr ""))'
          for name in ('MainSymbols', 'MicSymbols')), ')'])
    for target in (MAIN, MIC):
        copyfile(BASE.with_suffix('.kicad_pro'), target.with_suffix('.kicad_pro'))
    footprints = HERE / 'MainFootprints.pretty'
    copytree(HERE.parent / 'libs/easyeda2kicad.pretty', footprints, dirs_exist_ok=True)
    for item in board.GetFootprints():
        name = footprint_name(item)
        if (footprints / (name + '.kicad_mod')).exists():
            continue
        item.SetFPID(pcb.LIB_ID('MainFootprints', name))
        item.SetPosition(xy(0, 0))
        item.SetOrientationDegrees(0)
        for pad in item.Pads():
            pad.SetNetCode(0)
        pcb.FootprintSave(str(footprints), item)
    write(HERE / 'fp-lib-table', ['(fp_lib_table', '(version 7)',
        f'(lib (name "MainFootprints") (type "KiCad") (uri "{chr(36)}{{KIPRJMOD}}/MainFootprints.pretty") (options "") (descr ""))', ')'])


def xy(x, y):
    return pcb.VECTOR2I(pcb.FromMM(x), pcb.FromMM(y))


def pos(point):
    return tuple(round(pcb.ToMM(axis), 6) for axis in (point.x, point.y))


def placed(board, project, row, center, rotation=0, back=False):
    ref, value, footprint, nets, lcsc = row
    library, name = footprint.split(':')
    item = pcb.FootprintLoad(str(LIB / (library + '.pretty')), name)
    item.SetFPID(pcb.LIB_ID(library, name))
    item.SetReference(ref)
    item.SetValue(value)
    item.SetField('LCSC Part', lcsc)
    item.SetPosition(xy(*center))
    board.Add(item)
    if back:
        item.Flip(item.GetPosition(), pcb.FLIP_DIRECTION_LEFT_RIGHT)
    item.SetOrientationDegrees(rotation)
    item.Reference().SetLayer(pcb.B_Fab if back else pcb.F_Fab)
    for field in item.GetFields():
        if field.GetName() == 'LCSC Part':
            field.SetVisible(False)
            field.SetLayer(pcb.B_Fab if back else pcb.F_Fab)
    for pad in item.Pads():
        number = pad.GetNumber()
        if number in nets:
            pad.SetNet(board.FindNet(nets[number]))
    link(item, project)
    return item


def link(item, project):
    path = pcb.KIID_PATH()
    path.push_back(pcb.KIID(uid(project.name)))
    path.push_back(pcb.KIID(uid(project.name, item.GetReference())))
    item.SetPath(path)


def pad_points(item):
    return {pad.GetNumber(): pos(pad.GetPosition()) for pad in item.Pads() if pad.GetNumber().isdigit()}


def line(board, net, layer, *points, width=0.18):
    for start, end in zip(points, points[1:]):
        if start == end:
            continue
        item = pcb.PCB_TRACK(board)
        item.SetStart(xy(*start))
        item.SetEnd(xy(*end))
        item.SetWidth(pcb.FromMM(width))
        item.SetLayer(layer)
        item.SetNet(board.FindNet(net))
        board.Add(item)


def via(board, net, point):
    item = pcb.PCB_VIA(board)
    item.SetPosition(xy(*point))
    item.SetWidth(pcb.FromMM(0.6))
    item.SetDrill(pcb.FromMM(0.3))
    item.SetViaType(pcb.VIATYPE_THROUGH)
    item.SetLayerPair(pcb.F_Cu, pcb.B_Cu)
    item.SetNet(board.FindNet(net))
    board.Add(item)


def outline(board, points):
    for start, end in zip(points, points[1:] + points[:1]):
        item = pcb.PCB_SHAPE(board)
        item.SetShape(pcb.SHAPE_T_SEGMENT)
        item.SetStart(xy(*start))
        item.SetEnd(xy(*end))
        item.SetLayer(pcb.Edge_Cuts)
        item.SetWidth(pcb.FromMM(0.05))
        board.Add(item)


def legend(board, message, point, layer):
    text = pcb.PCB_TEXT(board)
    text.SetText(message)
    text.SetPosition(xy(*point))
    text.SetTextSize(xy(0.85, 0.85))
    text.SetTextThickness(pcb.FromMM(0.13))
    text.SetLayer(layer)
    text.SetMirrored(layer == pcb.B_SilkS)
    board.Add(text)


def zone(board, layer, points):
    item = pcb.ZONE(board)
    item.SetLayer(layer)
    item.SetNet(board.FindNet('GND'))
    item.SetLocalClearance(pcb.FromMM(0.18))
    item.SetMinThickness(pcb.FromMM(0.18))
    item.SetThermalReliefGap(pcb.FromMM(0.22))
    item.SetThermalReliefSpokeWidth(pcb.FromMM(0.22))
    item.SetPadConnection(pcb.ZONE_CONNECTION_FULL)
    path = item.Outline()
    path.NewOutline()
    for point in points:
        path.Append(*xy(*point))
    board.Add(item)


def module_board():
    board = pcb.BOARD()
    board.SetCopperLayerCount(2)
    board.GetDesignSettings().SetBoardThickness(pcb.FromMM(1.0))
    for net in ('GND', '+3V3', 'MIC_SCK', 'MIC_WS', 'MIC_SD'):
        board.Add(pcb.NETINFO_ITEM(board, net))
    jack = pad_points(placed(board, MIC, MODULE[0], (28,32.4)))
    mic = pad_points(placed(board, MIC, MODULE[1], (28,25.6), 180))
    cap = pad_points(placed(board, MIC, MODULE[2], (24.95,27.0)))
    pull = pad_points(placed(board, MIC, MODULE[3], (26.9,28.65), 180))
    placed(board, MIC, MODULE[4], (22.65,23))
    placed(board, MIC, MODULE[5], (33.35,23))
    edge = [(20,20), (36,20), (36,35.6), (20,35.6)]
    outline(board, edge)
    for layer in (pcb.F_Cu, pcb.B_Cu):
        zone(board, layer, edge)
    line(board, '+3V3', pcb.F_Cu, jack['1'], (24.875,27.405), cap['1'])
    line(board, '+3V3', pcb.F_Cu, cap['1'], (24.47,27.95), (26.114,27.95), mic['5'])
    line(board, 'MIC_SD', pcb.F_Cu, mic['6'], (28,27.48), (27.41,28.07), pull['1'], (27.41,29), (26.125,30.285), jack['2'])
    line(board, 'MIC_WS', pcb.F_Cu, mic['1'], (28.9,29.875), jack['4'])
    line(board, 'MIC_SCK', pcb.F_Cu, mic['4'], (25.95,26.142), (25.6,25.792))
    via(board, 'MIC_SCK', (25.6,25.792))
    line(board, 'MIC_SCK', pcb.B_Cu, (25.6,25.792), (28.417,25.792), (31.125,28.5))
    via(board, 'MIC_SCK', (31.125,28.5))
    line(board, 'MIC_SCK', pcb.F_Cu, (31.125,28.5), jack['6'])
    for pnt in ((26.3,25.2), (29.55,25.2), (30.3,26.2), (29.875,28.6), (27.375,32.1), (24.65,25.85), (27.75,29.75), (28,23.6)):
        via(board, 'GND', pnt)
    pcb.SaveBoard(str(MIC.with_suffix('.kicad_pcb')), board)


def main_board():
    board = pcb.LoadBoard(str(BASE.with_suffix('.kicad_pcb')))
    for item in list(board.GetFootprints()):
        if item.GetReference() in ('MK1', 'MK2'):
            board.Remove(item)
        else:
            item.SetFPID(pcb.LIB_ID('MainFootprints', footprint_name(item)))
            link(item, MAIN)
            for pad in item.Pads():
                if not pad.GetNumber() or pad.GetNetname():
                    continue
                name = f'unconnected-({item.GetReference()}-Pad{pad.GetNumber()})'
                if not board.FindNet(name):
                    board.Add(pcb.NETINFO_ITEM(board, name))
                pad.SetNet(board.FindNet(name))
    left = pad_points(placed(board, MAIN, MAIN_JACKS[0], (7.3,27.8), 90, True))
    right = pad_points(placed(board, MAIN, MAIN_JACKS[1], (41.75,3.25), 0, True))
    obsolete = {
        'MIC_WS': [(2.71,33.9), (2.71,34.452), (3.009,34.452), (3.421,34.863), (4.044,34.24), (4.044,32.764), (3.954,32.675), (41.71,3.1), (41.71,3.652), (41.913,3.652)],
        'MIC_SCK': [(3.54,32.1), (4.052,32.1), (4.052,31.979), (4.575,31.456), (42.54,1.3), (42.54,.748), (39.387,.748), (39.03,1.105)],
        'MIC1_SD': [(2.71,33), (3.448,33)],
        'MIC2_SD': [(41.71,2.2), (39.265,2.2), (39.03,2.435)],
        '+3V3': [(2.71,32.1), (1.841,32.333), (41.71,1.3), (40.841,1.533)],
        'GND': [(5.3,27.3), (45.3,1.3), (47.3,1.3), (47.3,3.3), (47.3,5.3)],
    }
    for item in list(board.GetTracks()):
        points = obsolete.get(item.GetNetname(), ())
        ends = [tuple(round(axis, 3) for axis in pos(point)) for point in (item.GetStart(), item.GetEnd())]
        if any(end in points for end in ends):
            board.Remove(item)
    back, front = pcb.B_Cu, pcb.F_Cu
    line(board, 'MIC_SCK', back, (4.5746,17.9271), (4.5746,24.35), (4.8996,24.675), left['6'])
    line(board, 'MIC_WS', back, (3.9539,19.6789), (3.9539,26.8), (4.3289,27.175), left['4'])
    line(board, 'MIC1_SD', back, (3.448,20.7476), (3.448,28.75), (4.373,29.675), left['2'])
    line(board, '+3V3', back, left['1'], (5.9,31.475), (5.9,32))
    via(board, '+3V3', (5.9,32))
    line(board, 'GND', back, left['3'], (6.175,28.425), (7.3,27.3))
    line(board, 'GND', back, left['5'], (5.925,25.925), (7.3,27.3))
    line(board, 'MIC_SCK', back, (20.0383,1.105), (33.7,1.105))
    via(board, 'MIC_SCK', (33.7,1.105))
    line(board, 'MIC_SCK', pcb.In2_Cu, (33.7,1.105), (45.5,1.105), (45.695,1.3))
    via(board, 'MIC_SCK', (45.695,1.3))
    line(board, 'MIC_SCK', back, (45.695,1.3), right['6'])
    line(board, 'MIC_WS', front, (42.552,4.2906), (42.552,2.75))
    via(board, 'MIC_WS', (42.552,2.75))
    line(board, 'MIC_WS', back, (42.552,2.75), (42.375,2.573), right['4'])
    line(board, 'MIC2_SD', back, (34.6101,6.8548), (35.6,5.8649), (35.6,3.55), (36.25,2.9), (38.15,2.9), (38.65,3.4), (39.325,3.4), (39.875,2.85), right['2'])
    line(board, '+3V3', back, (38.85,2.65), (38.625,2.425), right['1'])
    via(board, '+3V3', (38.85,2.65))
    for point in [(41.3,2.5), (43.625,2.65), (46.9,6.5), (48.25,2.4), (7.8,27.2)]:
        via(board, 'GND', point)
    line(board, 'GND', back, right['3'], (41.125,2.325), (41.3,2.5))
    line(board, 'GND', back, right['5'], (43.625,2.65))
    legend(board, 'J6 MIC L', (8.3,21.35), pcb.B_SilkS)
    legend(board, 'J7 MIC R', (42,7.8), pcb.B_SilkS)
    pcb.SaveBoard(str(MAIN.with_suffix('.kicad_pcb')), board)


if __name__ == '__main__':
    define_circuits()
    module_board()
    main_board()
