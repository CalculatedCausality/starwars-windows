"""Author the SLES-02034 campaign additions in memory. No installation or save policy."""
from hashlib import sha256
from struct import pack, pack_into, unpack_from

from level import Level
from script_compiler import compile_script


BIGCITY = '7f3246bfd31a57cbc785cacbcc0c0b5861d04053f7c2723fe4bd630eaa8293dc'
FINAL = '1f30aa3230f9a6ccaa6cc3b4f447c7b1adc2d6eae7e171f4a6a04b9dd53cf199'


def _open(data, digest):
    if not isinstance(data, bytes) or sha256(data).hexdigest() != digest:
        raise ValueError('Expected the original SLES-02034 level')
    return Level(data)


def _extend(level, script, hooks, source, **names):
    """Redirect steps to appended states. Retain every original step index.

    SLES scripts store their argument pool between the instruction and label
    tables. Compiler output uses the same layout, with its own step zero.
    """
    b = level.g
    slot = level.u32(9) + 4 * script
    old, = unpack_from('<I', b, slot)
    count, states, labels, args = unpack_from('<HHII', b, old)
    start = old + 12
    if start + 4 * count != args or labels < args:
        raise ValueError('Unexpected script layout')
    extra = compile_script(source, names)(0)
    size, added, lp, dp = unpack_from('<HHII', extra)
    code = b[start:args]
    # At a victory site dispatch immediately: even one extra tick would
    # postpone the original outcome when the optional speech is unavailable.
    for step, label in hooks.items():
        if not states <= label < states + added:
            raise ValueError('Invalid extension state')
        victory = code[4*step+1] & 127 == 54
        pack_into('<BBH', code, 4 * step, 255, 0x82, label)
        if victory:
            pack_into('<BBH', code, 4 * (step+1), 255, 0x89, 0)
    for i in range(1, size):
        branch, op, value = unpack_from('<BBH', extra, 12 + 4 * i)
        if not op & 128 and op != 1:
            value += (labels - args) // 2
        code.extend(pack('<BBH', branch, op, value))
    pool = b[args:labels] + extra[dp:lp]
    table = b[labels:labels + 2 * states]
    for offset in unpack_from(f'<{added}H', extra, lp):
        table.extend(pack('<H', count - 1 + offset))
    level.pad()
    at = len(b)
    pack_into('<I', b, slot, at)
    data = at + 12 + len(code)
    b.extend(pack('<HHII', len(code) // 4, states + added, data + len(pool), data))
    b.extend(code + pool + table)
    level.pad()


def _flyby(level):
    # One straight crossing perpendicular to camera 8 (1536 - 171).
    # Start and finish outside the frame; clear before the first exchange.
    flight = level.add_script("""
        RUN_STATE
        state fl
        DONE 610 else fly
        DIE 0
        END
        :fly
        MORE1 0
        IF 0 4 49 else move
        DIE 0
        END
        :move
        SPEED 5120
        GO 1 0 258
        DIE 0
        END
    """, {})
    # Red taxi: movement 5 bypasses floor and obstacle probes.
    # what=0 excludes incoming bumps. PICTURE would stop movement entirely.
    # Cross between the camera and the landing pad, above the ship.
    route = [(-7183, -13327, -7990), (-11279, -6233, -7990)]
    index = level.add(32, route, script=flight, here=False, facing=341)
    actor = level.record(index)
    pack_into('<I', level.g, actor, 0x800)  # THROUGH, no proximity respawn
    level.g[actor + 0x41] = 37
    # Unused other[10] on the landing Queen. Only state 0 enters this
    # extension; the conversation re-enters state 1 several times.
    level.g[level.record(49) + 0x24 + 10] = index
    _extend(level, 74, {16: 38}, """
        state fp
        MAKE 10 {flight}
        STATE 1
        RUN_STATE
        END
    """, flight=flight)


def restore_bigcity(data, *, flyby=True):
    """Keep the supplied escort and victory paths intact."""
    level = _open(data, BIGCITY)
    if flyby:
        _flyby(level)
    return level.finish() if flyby else bytes(level.g)


def restore_finale(data):
    level = _open(data, FINAL)
    force, promise = level.add_texts([
        (224, 'Qui-Gon is now one with the Force.'),
        (225, 'I must honor his memory by teaching Anakin.'),
    ])
    # Either stock victory can come first. The last reply clears 760 each
    # tick until it ends. Reuse that flag at the two original win sites.
    # If clip 40 ends first, win immediately without extra speech.
    _extend(level, 88, {120: 11}, """
        state dw
        STATE 12
        DONE 760 else finish
        DONE_OFF 759
        END
        :finish
        DONE_ON 760
        NEAR 0 2 32767
        SPECIAL 1 0 0
        END
        state ds
        DONE_ON 760
        END
    """)
    # The last reply set 759. Clip 40's end clears it, then use the same
    # five-tick beat as 88's replies. Check for contention on every tick
    # and abandon the addition after 20 ticks even if the signal is lost.
    # Reuse script 127's fixed shot of the pair instead of following the
    # kneeling player with slot 15. Like FEDSHIP 32, hide the HUD with
    # SCENE -1 1. Set the shot separately so Use can skip either line.
    _extend(level, 130, {79: 5}, """
        state fw
        STATE 9
        DONE 760 else start
        END
        :start
        DONE_ON 760
        SET 2 20
        SET 1 5
        STATE 10
        RUN_STATE
        state fm
        NEAR 0 2 32767
        LESS1 1
        IF 1 4 0 else next
        ASK 6 0 else next
        END
        :next
        STATE 8
        ASK 3 0 else free2
        RUN_STATE
        :free2
        ASK 6 0 else second
        RUN_STATE
        :second
        SAY -1 {promise}
        ASK 6 0 else win
        SET 1 74
        STATE 7
        END
        state fe
        NEAR 0 2 32767
        LESS1 1
        IF 1 4 0 else win
        ASK 6 0 else win
        END
        state go
        :win
        STATE 9
        SPECIAL 1 0 0
        END
        state ok
        NOTHING
        END
        state dw
        NEAR 0 2 32767
        ASK 4 0 else prompt
        STATE 8
        RUN_STATE
        :prompt
        ASK 3 0 else free1
        STATE 8
        RUN_STATE
        :free1
        ASK 6 0 else check
        STATE 8
        RUN_STATE
        :check
        IF 2 4 0 else finish
        LESS1 2
        DONE 759 else beat
        END
        :beat
        IF 1 4 0 else first
        LESS1 1
        END
        :first
        SAY 14 {force}
        ASK 6 0 else finish
        SCENE -1 1
        CAMERA 14
        SET 1 54
        STATE 6
        END
        :finish
        STATE 8
        RUN_STATE
    """, force=force, promise=promise)
    return bytes(level.g)
