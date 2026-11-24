import hashlib
import json
from collections import Counter
from xml.etree import ElementTree

import pcbnew as pcb

from build_candidate import BASE, HERE, MAIN, MIC, connector, pos


def checksum(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def board_netlist(board):
    return {(item.GetReference(), pad.GetNumber()): pad.GetNetname()
            for item in board.GetFootprints() for pad in item.Pads() if pad.GetNumber() and pad.GetNetname()}


def schematic_netlist(path):
    return {(node.attrib['ref'], node.attrib['pin']): net.attrib['name']
            for net in ElementTree.parse(path).findall('./nets/net') for node in net.findall('node')}


def original_footprints(board):
    replaced = {'MK1', 'MK2', 'J6', 'J7'}
    rows = {}
    for item in board.GetFootprints():
        if item.GetReference() in replaced:
            continue
        pads = Counter((pad.GetNumber(), '' if pad.GetNetname().startswith('unconnected-(') else pad.GetNetname(),
                        pos(pad.GetPosition()), pos(pad.GetSize()), pos(pad.GetDrillSize()), pad.GetAttribute())
                       for pad in item.Pads())
        rows[item.GetReference()] = (item.GetValue(), pos(item.GetPosition()), item.GetOrientationDegrees(), item.GetLayer(), pads)
    return rows


def original_signal_copper(board):
    edited = {'+3V3', 'GND', 'MIC_WS', 'MIC_SCK', 'MIC1_SD', 'MIC2_SD'}
    return Counter((item.GetNetname(), item.GetLayer(), pos(item.GetStart()), pos(item.GetEnd()),
                    item.GetWidth(pcb.F_Cu) if isinstance(item, pcb.PCB_VIA) else item.GetWidth())
                   for item in board.GetTracks() if item.GetNetname() not in edited)


def main():
    assert checksum(BASE.with_suffix('.kicad_pcb')) == '61b32ba07fcfcca21d9893b31e1515b27cf4e6e59af83aa894134bad9cf87e66'
    assert checksum(BASE.with_suffix('.kicad_pro')) == 'f1c93b556aa463de007e09eb219b3241d232376731678a475c599e48a8acb6b3'
    original, main_board, mic_board = [pcb.LoadBoard(str(project.with_suffix('.kicad_pcb'))) for project in (BASE, MAIN, MIC)]
    assert original_footprints(original) == original_footprints(main_board)
    assert original_signal_copper(original) == original_signal_copper(main_board)
    print('Preserved footprints:', len(original_footprints(main_board)))
    print('Preserved other-signal copper objects:', sum(original_signal_copper(main_board).values()))
    for name, board in [('main', main_board), ('mic', mic_board)]:
        actual = board_netlist(board)
        expected = schematic_netlist(HERE / (name + '-netlist.xml'))
        assert actual == expected, (name, actual.items() - expected.items(), expected.items() - actual.items())
        drc = json.loads((HERE / (name + '-drc.json')).read_text(encoding='utf-8'))
        assert not drc['unconnected_items'] and not drc['schematic_parity']
        print(name, 'pin/net pairs:', len(actual), 'filled zones:', sum(zone.IsFilled() for zone in board.Zones()),
              'thickness mm:', pcb.ToMM(board.GetDesignSettings().GetBoardThickness()))
    main_nets, mic_nets = board_netlist(main_board), board_netlist(mic_board)
    for ref, data in [('J6', 'MIC1_SD'), ('J7', 'MIC2_SD')]:
        for pin, net in connector(data).items():
            assert main_nets[(ref, pin)] == net
            assert mic_nets[('J1', pin)] == connector('MIC_SD')[pin]
            print(ref, pin, net, '-> J1', pin, mic_nets[('J1', pin)])
    assert all(main_nets[('U1', pin)] == net for pin, net in [('4','MIC_WS'), ('5','MIC_SCK'), ('6','MIC1_SD'), ('22','MIC2_SD')])
    for item in mic_board.GetFootprints():
        for pad in item.Pads():
            if pad.GetAttribute() == pcb.PAD_ATTRIB_NPTH:
                at = tuple(round(axis - 20, 3) for axis in pos(pad.GetPosition()))
                print('NPTH:', item.GetReference(), at, 'drill mm:', pcb.ToMM(pad.GetDrillSize().x))


if __name__ == '__main__':
    main()
