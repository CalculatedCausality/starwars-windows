"""Convert verified SLES_020.34 player and combat data to native resources."""
from hashlib import sha256
from struct import pack_into, unpack_from


def sections(source: bytes) -> dict[str, bytes]:
    # The native callback slots and the following file positions are specific
    # to this revision. Reject other inputs before interpreting any record.
    if sha256(source).hexdigest() != "b6e30fc43988623c31eee487ceec75cd827ac1a9eb824490200582f3edbb4196":
        raise ValueError("Expected the unmodified European SLES_020.34")

    weapons = bytearray(source[0x6AA84:0x6ABA4])
    for offset in range(4, len(weapons), 24):
        address, = unpack_from("<I", weapons, offset)
        stance, remainder = divmod(address - 0x8007A1F4, 24)
        if remainder or not 0 <= stance < 4:
            raise ValueError("Invalid weapon stance")
        pack_into("<I", weapons, offset, stance)

    # Keep ShotKind's scalar layout. Slot 34 also references bubble.spr in
    # its second art field (unk8). The native renderer owns both art choices.
    shots = bytearray(source[0x69B80:0x6A708])
    for offset in range(0, len(shots), 72):
        pack_into("<II", shots, offset + 4, 0, 0)
        pack_into("<I", shots, offset + 60, 0)  # action supplied by dispatch.h

    return {
        "PSHT": bytes(shots),
        "PMUZ": source[0x6A708:0x6A738],
        "PANI": source[0x6A9F4:0x6AA84],
        "PCAM": source[0x6AA64:0x6AA84],
        "PWEA": bytes(weapons),
        "PSTR": source[0x6ABA4:0x6AF24],
        "PHNG": source[0x6AF24:0x6AF34],
        "PDIE": source[0x6AF44:0x6AF54],
        "PBRK": source[0x6AF54:0x6AF64],
        "PCRY": source[0x6AF64:0x6AF74],
        "PFST": source[0x6AF74:0x6AF94],
        "PBOO": source[0x6AFB4:0x6AFC4],
        "PJMP": source[0x6AFC4:0x6AFD4],
        "PAMM": source[0x6B358:0x6B388],
        "PHIT": source[0x6B478:0x6B868],
    }
