"""Check the firmware's software-transpose math against the panel-verified reference.

Reference: C:\\esp\\screen-test-native-orient-F\\main\\screen_main.c
  logical_from_native()  -- ORIENT 1, MIRROR_LOGICAL_X 0 (verified upside-up on the real panel)

Firmware: main/boards/car-robot/car_robot_board.cc
  NativeXFromLogicalY / NativeYFromLogicalX / LogicalXFromNativeY / LogicalYFromNativeX
  + CarRobotDisplay::FlushTransposed index math

The test does not run the firmware; it re-implements both sides and checks that every
logical pixel lands in the same native pixel position the reference proved correct.
"""

LW, LH = 502, 410          # logical landscape canvas
NW, NH = 410, 502          # native panel window


def ref_logical_from_native(nx, ny, orient, mirror):
    """screen_main.c, unchanged."""
    if orient == 0:
        lx = ny
        ly = LH - 1 - nx
    else:
        lx = LW - 1 - ny
        ly = nx
    if mirror:
        lx = LW - 1 - lx
    return lx, ly


def fw_mapping(orient, mirror):
    """car_robot_board.cc: NativeXFromLogicalY / NativeYFromLogicalX and their inverses."""
    if orient == 0:
        nx_of_ly = lambda ly: (LH - 1) - ly
        ny_of_lx = (lambda lx: (LW - 1) - lx) if mirror else (lambda lx: lx)
        ly_of_nx = lambda nx: (LH - 1) - nx
        lx_of_ny = (lambda ny: (LW - 1) - ny) if mirror else (lambda ny: ny)
    else:
        nx_of_ly = lambda ly: ly
        ny_of_lx = (lambda lx: lx) if mirror else (lambda lx: (LW - 1) - lx)
        ly_of_nx = lambda nx: nx
        lx_of_ny = (lambda ny: ny) if mirror else (lambda ny: (LW - 1) - ny)
    return nx_of_ly, ny_of_lx, ly_of_nx, lx_of_ny


def flush_pixels(area, orient, mirror):
    """Re-run FlushTransposed for one logical area; yield (native_x, native_y, logical_x, logical_y)."""
    x1, y1, x2, y2 = area
    nx_of_ly, ny_of_lx, ly_of_nx, lx_of_ny = fw_mapping(orient, mirror)

    nx0, nx1 = min(nx_of_ly(y1), nx_of_ly(y2)), max(nx_of_ly(y1), nx_of_ly(y2))
    ny0, ny1 = min(ny_of_lx(x1), ny_of_lx(x2)), max(ny_of_lx(x1), ny_of_lx(x2))
    rows = ny1 - ny0 + 1
    cols = nx1 - nx0 + 1

    # the destination buffer must hold exactly the logical area, transposed
    assert rows == x2 - x1 + 1, f"rows {rows} != logical width {x2 - x1 + 1}"
    assert cols == y2 - y1 + 1, f"cols {cols} != logical height {y2 - y1 + 1}"

    for r in range(rows):
        ny = ny0 + r
        lx = lx_of_ny(ny)
        assert x1 <= lx <= x2, f"source column {lx} outside area [{x1},{x2}]"
        for c in range(cols):
            nx = nx0 + c
            ly = ly_of_nx(nx)
            assert y1 <= ly <= y2, f"source row {ly} outside area [{y1},{y2}]"
            yield nx, ny, lx, ly


def check(orient, mirror):
    # 1. my inverse mapping == reference forward mapping, every native pixel
    _, _, ly_of_nx, lx_of_ny = fw_mapping(orient, mirror)
    for ny in range(NH):
        for nx in range(NW):
            want = ref_logical_from_native(nx, ny, orient, mirror)
            got = (lx_of_ny(ny), ly_of_nx(nx))
            assert got == want, f"orient={orient} mirror={mirror} native({nx},{ny}): {got} != {want}"

    # 2. full-canvas flush covers every native pixel exactly once, with the right source pixel
    seen = {}
    for nx, ny, lx, ly in flush_pixels((0, 0, LW - 1, LH - 1), orient, mirror):
        assert (nx, ny) not in seen, f"native({nx},{ny}) written twice"
        seen[(nx, ny)] = (lx, ly)
    assert len(seen) == NW * NH, f"covered {len(seen)} of {NW * NH}"
    for (nx, ny), (lx, ly) in seen.items():
        assert (lx, ly) == ref_logical_from_native(nx, ny, orient, mirror)

    # 3. partial areas (LVGL flushes 502x20 strips and small widget rects) map into range
    areas = [(0, 0, LW - 1, 19), (0, 390, LW - 1, LH - 1), (120, 40, 260, 59),
             (200, 100, 200, 100), (17, 3, 33, 8), (LW - 1, LH - 1, LW - 1, LH - 1)]
    for area in areas:
        x1, y1, x2, y2 = area
        px = list(flush_pixels(area, orient, mirror))
        assert len(px) == (x2 - x1 + 1) * (y2 - y1 + 1), f"area {area} pixel count"
        for nx, ny, lx, ly in px:
            assert 0 <= nx < NW and 0 <= ny < NH, f"area {area} native ({nx},{ny}) out of panel"
        # every pixel of the area is carried exactly once
        assert sorted((lx, ly) for _, _, lx, ly in px) == sorted(
            (lx, ly) for ly in range(y1, y2 + 1) for lx in range(x1, x2 + 1))

    # 4. byte swap: RGB565 0xF800 must go on the wire as F8 00
    v = 0xF800
    swapped = ((v >> 8) | (v << 8)) & 0xFFFF
    assert swapped.to_bytes(2, "little") == b"\xF8\x00", hex(swapped)

    print(f"OK  orient={orient} mirror={mirror}: "
          f"{NW * NH} native pixels, {len(areas)} partial areas, byte order")


for orient in (1, 0):
    for mirror in (0, 1):
        check(orient, mirror)
print("all four ORIENT/MIRROR combinations agree with the reference mapping")
