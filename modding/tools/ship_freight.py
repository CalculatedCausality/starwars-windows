"""Optional freight investigation in Expanded FEDSHIP. All heights are deck-relative."""
from field import FLOOR
from mission import after, camera, dead, enter, hide, move, press, ship_log, show, signal, wake


ship_materials = dict(pad=1693, lamp=1968, panel=108, crate=317, steel=114, ribs=307,
                      unlit=330, casing=706, terminal=2638, frame=595,
                      vent=250, strip=2044, dark=47, conduit=647)


def _station(m, name, x, y, z, facing, depth):
    """Build out from the hand, in the operator's right/forward coordinates."""
    dx, dy = facing

    def box(left, right, front, back):
        a, b = x+dy*left+dx*front, x+dy*right+dx*back
        c, d = y-dx*left+dy*front, y-dx*right+dy*back
        return min(a, b), max(a, b), min(c, d), max(c, d)

    # The socket centre is 27/58 across the original panel, 19/42 down.
    # Mission walls start at the top, so use the upright pair of hand tiles.
    # The front of the lit button is also the face tested by Use.
    key = box(-28, 28, 0, 4)
    switch = m.button(m.piece(name, key, z+154, 56, 'dark', 'lamp'))
    off = m.piece(name+'Off', key, z+154, 56, 'dark', 'unlit', hidden=True)
    plate = m.piece(name+'Plate', box(-92, 106, 4, 12), z+108, 136, 'dark', 'terminal')
    base = m.piece(name+'Base', box(-100, 108, 12, depth), z, 244, 'dark', 'conduit')
    m.piece(name+'Display', box(-102, 110, 16, 28), z+244, 120, 'dark', 'casing')
    m.piece(name+'Housing', box(-108, 116, 28, depth), z+244, 128, 'ribs', 'conduit')
    return switch, off, plate, base


def freight_decks(m, level):
    # The old locker and power relay are still independent of one another.
    m.when(enter((-2300, -1280, 8750, 9390)), then=[ship_log(
        'Customs seizure 314',
        'Consignee: Theed infirmary. Six cases of bacta. Duty paid in full. '
        'A second stamp on the docket reads: Held for inspection by ship security.',
        'Receipt copy: west security office.')])
    m.when(dead('securityTeam'), then=[ship_log(
        'Two sets of seals',
        'The case in the locker has two seals. The one underneath belongs to the infirmary. '
        'The one on top is for a droid transport bound for Naboo.',
        'Forwarded to freight inspection at the steam shaft.')])
    m.when(press('breaker'), press('relay'), then=[ship_log(
        'Gunnery circuit',
        'The hangar guns drew power from this relay while the Republic cruiser was still docked. '
        'A copy of the firing order went to the lower deck.',
        'Backup: berth recorder, east of the lower lift.')])
    manifest = _inspection(m, level)
    _recorder(m, level, manifest)


def _inspection(m, level):
    z = -22016 - FLOOR
    # South of the corner patrolled by the destroyers. A blast screen rises
    # behind the operator, leaving an escape along the west wall.
    m.when(enter((3550, 4096, 11408, 12800)), then=[ship_log(
        'Inspection bay',
        'A freight droid took consignment 314 across the steam shaft. The overload alarm '
        'sounded on the outward trip. The droid came back empty.',
        'Bridge control: south wall, at the bend in the vent.')])
    freight, off, _, _ = _station(m, 'freight', 3884, 11136, z, (0, -1), 80)
    m.piece('bridgeColumn', (3770, 3998, 10940, 11056), z, 384, 'steel', 'frame')
    guard = m.piece('blastScreen', (3780, 4096, 11620, 11660), z-264, 260, 'steel', 'panel')
    m.when(enter((3640, 4050, 11136, 11370)), then=[
        move(guard, z=264, ticks=8), after(82, move(guard, ticks=12))])

    # Start the original grate (#41) with the bridge so its far lip clears
    # before the player crosses. Without the switch, the original approach
    # still drops the grate. The return route is down the open shaft.
    extend, retract = [], []
    for i, (x, dx) in enumerate(((6136, 260), (6932, -260))):
        for name, y, depth, material in (('leaf', 11792, 224, 'vent'),
                                         ('edge', 11776, 16, 'ribs'),
                                         ('rim', 12016, 16, 'ribs')):
            panel = m.piece(name+str(i), (x, x+272, y, y+depth),
                            z-14, 26, material, 'steel', hidden=True)
            extend.extend([show(panel), move(panel, x=dx, ticks=32)])
            retract.extend([move(panel, ticks=24), after(25, hide(panel))])
    m.when(press(freight), then=[hide(freight), show(off), signal(41), *extend,
        camera((6130, 11904, z+220), (6690, 11904, z+28), 38), ship_log(
        'Bridge extended',
        'Service crossing authorised. The freight doors on the far side will open for the '
        'next inspection. The two spans retract as soon as the load is clear.',
        'Below the grating: access to the service tunnels.')])
    m.when(press(freight), enter((7240, 7712, 11740, 12064)), then=retract)

    # The loader separates the crates as the player rounds the duct.
    # Keep the landing clear and the reader physically behind the cargo.
    manifest, off, _, _ = _station(m, 'manifest', 8496, 11904, z, (1, 0), 144)
    m.piece('bulkhead', (8640, 8704, 11520, 12288), z, 512, 'steel', 'frame')
    m.piece('rail', (8496, 8640, 11520, 12288), z+372, 72, 'steel', 'ribs')
    split, stow = [], []
    for i, (y, dy) in enumerate(((11776, -172), (11904, 172))):
        case = m.piece(f'cargo{i}', (8336, 8496, y, y+128), z, 256, 'ribs', 'crate')
        band = m.piece(f'seal{i}', (8328, 8336, y, y+128), z+106, 54, 'dark', 'casing')
        grip = m.piece(f'grip{i}', (8360, 8480, y+8, y+120), z+256, 28, 'steel', 'pad')
        ram = m.piece(f'ram{i}', (8400, 8456, y+38, y+90), z+284, 88, 'dark', 'ribs')
        trolley = m.piece(f'trolley{i}', (8360, 8496, y+4, y+124), z+372, 72, 'steel', 'conduit')
        post = 11520 if i == 0 else 12208
        m.piece(f'hoist{i}', (8448, 8640, post, post+80), z, 372, 'steel', 'conduit')
        m.piece(f'lamp{i}', (8424, 8448, post, post+80), z+266, 76, 'steel', 'strip')
        for part in (case, band, grip, ram, trolley):
            split.append(move(part, y=dy, ticks=25))
            if part != trolley:
                stow.append(move(part, y=dy, z=84, ticks=20))
    # Let the player see the hand through the opening before reaching it.
    m.when(enter((7490, 8312, 11520, 12288)), then=[*split, ship_log(
        'A false bottom',
        'The label gives the weight of six cases of bacta. The scale reads nearly four times that. '
        'A second scan shows folded battle droids under the trays.',
        'Declared contents: medical supplies only.')])
    assert level.actors[118]['name'] == 'pwrbacta'
    m.group('medicine', [m.pickup(level, 118, (8080, 11904, -22004))])
    m.when(press(manifest), then=[
        hide(manifest), show(off), *stow, wake('medicine'),
        ship_log('Loading order amended',
                 'The loader has sent the droids back to stores. The infirmary shuttle has its bacta, '
                 'but the hangar still lists the flight as impounded.',
                 'Release pending clearance from the lower hangar.')])
    return manifest


def _recorder(m, level, manifest):
    z = -24064 - FLOOR
    # Leave the companion and the security patrol's entire path clear. The
    # recorder fits beyond them in the northern end of the maintenance arm.
    m.when(enter((2340, 3040, -3080, -2850)), then=[ship_log(
        'Departure register',
        'The Republic cruiser appears twice. Flight control cleared it to leave. '
        'The salvage crew weighed the wreckage in the same berth.',
        'Flight control: north end of the eastern catwalk.')])
    open_gate = []
    for i, (h, dz) in enumerate(((0, -264), (256, 264))):
        shutter = m.piece(f'iris{i}', (3584, 3840, 1152, 1220), z+h, 256, 'steel', 'ribs')
        bolt = m.piece(f'bolt{i}', (3600, 3824, 1140, 1152), z+212+i*44, 44, 'steel', 'casing')
        for p in (shutter, bolt):
            open_gate.extend([move(p, z=dz, ticks=22), after(23, hide(p))])
    m.when(enter((3584, 3840, 440, 1136)), then=[*open_gate, ship_log(
        'Berth recorder',
        'The forward clamps were still locked when the guns fired. '
        'Flight control marked the cruiser clear of the hangar eleven seconds later.',
        'Last transmission: docking clearance, Republic cruiser.')])
    comm, off, plate, stores = _station(m, 'transmitter', 3712, 2020, z, (0, 1), 128)
    m.piece('array', (3596, 3828, 2148, 2212), z, 432, 'steel', 'frame')
    m.piece('conduit', (3596, 3828, 2212, 2400), z, 480, 'dark', 'conduit')
    assert level.actors[54]['name'] == 'pwrthrm1'
    m.group('ordnance', [m.pickup(level, 54, (3712, 2084, -24052))])
    open_stores = []
    for part in (off, plate, stores):
        open_stores.extend([move(part, z=-248, ticks=15), after(16, hide(part))])
    # A second working socket on the rear wall is exposed when the drawer
    # lowers. It uses a separate Use animation, never the transmitter press.
    gun = m.button(m.piece('hangarGuns', (3684, 3740, 2136, 2140), z+154, 56,
                           'dark', 'lamp', hidden=True))
    socket = m.piece('gunSocket', (3620, 3818, 2140, 2148), z+108, 136,
                     'dark', 'terminal', hidden=True)
    m.when(press(comm), then=[
        hide(comm), show(off), *open_stores, after(17, wake('ordnance')),
        after(17, show(gun)), after(17, show(socket)),
        ship_log('Firing record sent',
                 'A copy of the gun log reached Theed before the channel closed. The entry for '
                 'the cruiser still bears the seal of the Trade Federation.',
                 'Lower hangar guns switched to local control.')])

    # The same transmission carries the amended manifest if we found it.
    # The extra stores are only released when the two records agree.
    assert level.actors[123]['name'] == 'pwrrckt1'
    m.group('reserve', [m.pickup(level, 123, (3712, 928, -24052))])
    m.when(press(comm), press(manifest), then=[
        ship_log('Flight control check',
                 'The cargo weight on the amended manifest matches the load aboard the '
                 'infirmary shuttle. The impound order has been struck from the register.',
                 'Flight 314: cleared for departure.'),
        after(24, wake('reserve')), after(24, ship_log(
            'Flight 314 is clear',
            'The clamps opened. A single medical shuttle left the hangar. '
            'Its first transmission to Theed lists six cases of bacta and no other cargo.',
            'Destination: Theed. Escort: none.'))])
