"""SLES-02034 RACE: optional porter errand and Kreg's informant dialogue."""
from hashlib import sha256
from struct import pack, pack_into
from textwrap import wrap

from level import Level
from mos_espa_ground import check_placements
from scripts import Level as Scripts, OPS

RACE = '1e9e2419e54f3977e9b42899819972106b5d51a50d636af61ca7bef99cfe7ae5'
JIRA = (11200, -5248, -22784)
PORTER = (5696, -384, -24064)  # lounge steps, west of pedestrian 90's turn


def _beside(position):
    x, y, z = position
    return x+192, y, z  # both face east


# Local quest bits. Do not reuse 66 (the generic item script can set it).
REQUEST, GIVEN, HELD, RETURNED, PAID, OFFER = range(973, 979)
SECOND = 454  # restored script 23's second drink
CAPTIONS = {
    118: 'Hello, Jira. What are you selling?',
    119: 'Hello, Jira. How are you today?',
    120: "I'm sorry, Jira, but I don't have time to talk.",
    121: 'I need a paddy frog for a friend of mine.',
    122: 'Paddy frogs? What manner of creature is this?',
    123: 'I hope your stand overflows with customers. I must go now.',
    124: 'What are you selling?',
    125: "I don't have any truguts, but I can give you Republic credits.",
    126: "That's too expensive. I'll look elsewhere.",
    127: "Perhaps I'll buy one later. Right now I must go watch Anakin win the Podrace.",
    707: 'Yes, I did. Here it is.',
    708: 'Not yet.',
    2243: 'Did...did you come across any paddy frogs?',
    2244: "It's wonderful! Thank you!",
    2245: 'Here you are, O most festive Jabba. Enjoy this paddy frog, your Voluminousness.',
    2246: 'You saved my life! Here, let me give you something for your troubles!',
    2352: "Hello, I'm Jira, one of Mos Espa's oldest residents.",
    2353: 'Fruits, hydroponic vegetables, and paddy frogs.',
    2354: "I'm tired and this heat is almost unbearable, but my stand has been busy all morning.",
    2355: 'Well, I can sell you one for seven truguts.',
    2356: 'A paddy frog is an ill-tempered reptile from Klatooine. We keep them in small tanks '
          'filled with brandy to prevent them from attacking and killing one another.',
    2357: "I'm sorry, but I can only deal in truguts and peggats.",
    2358: "You're friends with Anakin? Why didn't you say so? He's the most generous boy in all "
          'of Mos Espa. Here, take this paddy frog as a gift.',
}


def _captions(level):
    # Like stock #72, the long explanation takes four subtitle rows.
    b = level.g
    n, table, start = (level.u32(i) for i in (2, 3, 4))
    index = b[table:table + n*4]
    text = b[start:level.text_end]
    indices = {}
    for speech, line in CAPTIONS.items():
        rows = wrap(line, 47)
        assert len(rows) <= 4
        indices[speech] = len(index)//4
        index += pack('<HH', speech, len(text))
        text += bytes([len(rows)]) + '\r'.join(rows).encode('ascii') + b'\0'
    assert len(text) < 65536
    pack_into('<III', b, 8, len(index)//4, len(b), len(b)+len(index))
    b.extend(index + text)
    level.pad()
    return indices


def _free(fail, checks=(2, 3, 5, 6)):
    # ASK 3 is the frame snapshot. Check live line, answer and cinematic too.
    return '\n'.join(f'ASK {ask} 0 else {fail}{ask}\nEND\n:{fail}{ask}'
                     for ask in checks)


def _menu(name, prompt, replies, anim=4):
    """Only an unanswered, owned TALK can hold a question. Drop denied prompts."""
    steps = [f'state {name}', f'TALK -1 {anim} {prompt} else cancel{name}']
    for i, (answer, action) in enumerate(replies):
        nxt = f' next {name}{i+1}' if i+1 < len(replies) else ''
        steps.extend((f':{name}{i}', f'ANSWER {answer}{nxt}', action, 'END'))
    steps.extend((f':cancel{name}', 'STATE 0', 'END'))
    return '\n'.join(steps)


def _to(label):
    return 'STATE {state.' + label + '}'


EXIT = 'TALK_END\nSTATE 0\nSET 1 12'


def _start():
    return f"""DEAD else alive
    DIE 1
    END
    :alive
    RUN_STATE
    state wa
    LESS1 1
    IF 1 0 0
    NEAR 0 2 210
    ASK 0 0
    {_free('open')}
    """


def _jira(t, frog):
    leave = (t[123], EXIT)
    # MAKE has no failure branch. Remember the offer across despawns and
    # give the frog one full actor pass to acknowledge delivery before speaking.
    gift = f'{EXIT}\nDONE_ON {OFFER}\n{_to("mk")}\nRUN_STATE'
    buy = (t[121], _to('pr'))
    later = [(t[126], EXIT), (t[127], gift)]
    return '\n'.join([
        _start(), f'DONE {GIVEN} else available', 'END', ':available',
        f'DONE {REQUEST}', f'DONE {OFFER} else intro', _to('mk'), 'RUN_STATE',
        ':intro', _to('hi'), 'RUN_STATE',
        f'state mk\nMAKE 0 {frog}\nSET 1 12\n{_to("ck")}\nEND',
        f'state ck\n{_to("ok")}\nEND',
        # Muted ASK 6 still counts the closed prompt's reading time.
        f'state ok\nSTATE 0\nDONE {GIVEN}\nNEAR 0 2 350\n{_free("gift",(2,3,5))}\nSAY -1 {t[2358]}\nEND',
        _menu('hi', t[2352], [(t[118], _to('st')), (t[119], _to('ho')), (t[120], EXIT)]),
        _menu('ho', t[2354], [(t[124], _to('st')), leave]),
        _menu('st', t[2353], [buy, (t[122], _to('fr')), leave]),
        _menu('fr', t[2356], [buy, leave]),
        _menu('pr', t[2355], [(t[125], _to('no')), *later]),
        _menu('no', t[2357], later),
    ])


def _porter(t, reward):
    # Open only after collecting the stake or making the bet. Jabba's own
    # script owns WORLD[3], the champion, and all audience camera switches.
    ask = (214, _to('up'))
    race = (215, _to('se'))
    leave = (216, EXIT)
    accept = f'DONE_ON {REQUEST}\n{_to("he")}'
    give = f'{EXIT}\nDONE_OFF {HELD}\nDONE_ON {RETURNED}\n{_to("ty")}\nRUN_STATE'
    steps = [_start(), f"""DONE {RETURNED} else audience
        DONE {PAID} else retry
        END
        :retry
        MAKE 0 {reward}
        SET 1 30
        END
        :audience
        DONE 64 else wager
        STATE {{state.go}}
        RUN_STATE
        :wager
        DONE 457
        STATE {{state.go}}
        RUN_STATE
        state go
        DONE {HELD} else need
        STATE {{state.ha}}
        RUN_STATE
        :need
        DONE {REQUEST} else greet
        STATE {{state.re}}
        RUN_STATE
        :greet
        STATE {{state.hi}}
        RUN_STATE""",
        _menu('hi', 499, [(213, _to('me')), ask, race, (112, EXIT)]),
        _menu('me', 500, [ask, race, leave]),
        _menu('up', 501, [(217, accept), race, leave], 5),
        _menu('he', 503, [(218, _to('wh')), race, leave], 5),
        _menu('wh', 502, [(219, EXIT), race, leave], 6),
        _menu('se', 504, [(220, _to('il')), ask, leave]),
        _menu('il', 505, [(221, _to('an')), ask, leave]),
        _menu('an', 506, [ask, leave], 5),
        _menu('re', 507, [(218, _to('wh')), race, (t[708], EXIT)]),
        _menu('ha', t[2243], [(t[707], give), (t[708], EXIT)]),
    ]
    # Release the answer immediately. Never hold the player or camera for the
    # presentation. Each line gets one attempt; finish on skip, timeout or loss.
    for label, key, nxt in [('ty', 2244, 'ja'), ('ja', 2245, 'gi'), ('gi', 2246, None)]:
        steps.append(f'state {label}\nSTATE {{state.rw}}\nNEAR 0 2 350')
        steps.append(f'ASK 2 0 else {label}ok\nEND\n:{label}ok\nSAY -1 {t[key]}')
        if nxt:
            steps.append(f"""ASK 6 0
                SET 2 330
                STATE {{state.{nxt[0]}w}}
                END
                state {nxt[0]}w
                LESS1 2
                IF 2 4 0 else {label}end
                NEAR 0 2 350 else {label}end
                ASK 6 0 else {label}next
                END
                :{label}next
                ASK 3 0 else {label}clear
                :{label}end
                STATE {{state.rw}}
                END
                :{label}clear
                STATE {{state.{nxt}}}
                RUN_STATE""")
        else:
            steps.append('END')
    steps.append(f'state rw\nMAKE 0 {reward}\nSET 1 30\nSTATE 0\nEND')
    return '\n'.join(steps)


def _kreg(level):
    # Preserve every stock branch, including the four original paid tips.
    # Reassemble in order, using symbolic destinations across insertions.
    original, labels = Scripts(level.g).steps(112)
    source = []
    for i, other, op, args in original[1:]:
        if i == 115:
            source.append(f"""IF 1 4 1 else stock
                ASK 0 0 else stock
                NEAR 0 2 160 else stock
                DONE 452 else stock
                {_free("q",(2,3,6,5))}
                SET 1 200
                DONE {SECOND} else unpaid
                CHOOSE 6
                CHOICE 0 next thirsty
                SAY -1 78
                END
                :thirsty
                CHOICE 1
                SAY -1 79
                END
                :unpaid
                DONE 62 else spare
                STATE {{state.ju}}
                RUN_STATE
                :spare
                DONE 63 else tips
                STATE {{state.ju}}
                RUN_STATE
                :tips
                CHOOSE 6
                CHOICE 0 next another
                SAY -1 75
                END
                :another
                CHOICE 1
                SAY -1 69
                END
                :stock""")
        source.append(f':s{i}')
        if op == 1:
            assert labels.index(i) == sum(x.startswith('state ') for x in source)
            source.append('state ' + args)
            continue
        name, count, question = OPS[op]
        fields = [name, *map(str, args[:count])]
        if i == 90:
            fields.extend(('next', 'info'))
        elif 0 < other < 255:
            fields.extend(('else' if question else 'next', f's{i+other}'))
        source.append(' '.join(fields))
    source.extend([':info', 'ANSWER 145', _to('in'), 'END'])
    for name, text in [('ju', 71), ('in', 72)]:
        source.append(f"""state {name}
            TALK -1 2 {text} else cancel{name}
            ANSWER 140 next no{name}
            TALK_END
            STATE 1
            SET 1 125
            DONE 63 else one{name}
            DONE_OFF 63
            STATE {{state.ok}}
            RUN_STATE
            :one{name}
            DONE 62
            DONE_OFF 62
            STATE {{state.ok}}
            RUN_STATE
            :no{name}
            ANSWER 144
            TALK_END
            :cancel{name}
            STATE 1
            SET 1 125
            END""")
    source.append(f"""state ok
        STATE 1
        DONE 453 else first
        DONE_ON {SECOND}
        SAY -1 73
        END
        :first
        DONE_ON 453
        BONE 11 1
        SAY -1 73
        END""")
    replacement = level.add_script('\n'.join(source), {})
    # Keep the original id, with no duplicate character or live script slot.
    table = level.u32(9)
    address = level.u32(table//4+replacement)
    pack_into('<I', level.g, table+4*112, address)
    rebuilt = Scripts(level.g).steps(replacement)[1]
    for i in range(len(labels)-1):
        level.g[address+12+4*rebuilt[i]] = rebuilt[i+1]-rebuilt[i]
    pack_into('<I', level.g, 32, replacement)
    del level.g[-4:]


def restore_race(data):
    if not isinstance(data, bytes) or sha256(data).hexdigest() != RACE:
        raise ValueError('Expected original SLES-02034 RACE.LVL')
    level = Level(data)
    t = _captions(level)
    _kreg(level)
    frog = level.add_script(f"""DONE_ON {GIVEN}
        RUN_STATE
        state fr
        NEAR 0 2 120
        DONE_ON {HELD}
        SPECIAL 18 164 0 else collect
        :collect
        DIE 1
        END""", {})
    reward = level.add_script(f'RUN_STATE\nstate hp\nDONE_ON {PAID}\nEND', {})
    # Byte-sized MAKE targets first. Actor numbers themselves are signed shorts.
    first = len(level.table)
    f = level.add(39, [_beside(JIRA)], script=frog, here=False)
    hp = level.add(218, [_beside(PORTER)], script=reward, here=False)
    level.g[level.record(f)+65] = 46
    for i in (f, hp):
        q = level.record(i)
        level.g[q+4] = 0
        pack_into('<HH', level.g, q+20, 0, 0)
    for src, pos, kind, item, code in [
            (12, JIRA, 15, f, _jira(t, frog)),
            (122, PORTER, 38, hp, _porter(t, reward))]:
        script = level.add_script(code, {})
        actor = level.add(src, [pos], script=script, others=[item], facing=3072)
        q = level.record(actor)
        # FIRM + THROUGH with what=0: visible, untargetable by contact.
        # PICTURE would leave BODY_THERE clear and hide the speaker.
        pack_into('<I', level.g, q, 0x821)
        pack_into('<HH', level.g, q+20, 1152, 1536)
        level.g[q+24] = 0
        assert level.g[q+65] == kind
    check_placements(data, level, first)
    return level.finish()
