"""Locate a method body in an uncompressed, locally extracted Scaleform film."""
import struct
import sys
from pathlib import Path


def abc_blocks(data):
    if data[:3] not in (b"GFX", b"FWS"):
        raise ValueError("Expected an uncompressed film")
    offset = 8 + (5 + 4 * (data[8] >> 3) + 7) // 8 + 4
    while offset + 2 <= len(data):
        header, = struct.unpack_from("<H", data, offset)
        offset += 2
        tag, size = header >> 6, header & 63
        if size == 63:
            size, = struct.unpack_from("<I", data, offset)
            offset += 4
        if tag == 82:
            yield data[data.index(0, offset + 4, offset + size) + 1:offset + size]
        offset += size


def body_indices(data, target_class, target_method):
    pos = 4

    def u8():
        nonlocal pos
        value = data[pos]
        pos += 1
        return value

    def u30():
        value = 0
        for shift in range(0, 35, 7):
            byte = u8()
            value |= (byte & 127) << shift
            if byte < 128:
                break
        return value

    def take(n):
        nonlocal pos
        result = data[pos:pos+n]
        pos += n
        return result

    def skip_u30(n):
        for _ in range(n):
            u30()

    for _ in range(2):
        skip_u30(max(0, u30()-1))
    take(max(0, u30()-1)*8)
    strings = [""] + [take(u30()).decode("utf8", errors="replace") for _ in range(1, u30())]
    for _ in range(1, u30()):
        u8()
        u30()
    for _ in range(1, u30()):
        skip_u30(u30())
    names = [""]
    for _ in range(1, u30()):
        kind = u8()
        s = 0
        if kind in (7, 13):
            u30()
            s = u30()
        elif kind in (15, 16):
            s = u30()
        elif kind in (17, 18):
            pass
        elif kind in (9, 14):
            s = u30()
            u30()
        elif kind in (27, 28):
            u30()
        elif kind == 29:
            u30()
            skip_u30(u30())
        else:
            raise ValueError(f"Unknown multiname {kind}")
        names.append(strings[s])
    for _ in range(u30()):
        argc = u30()
        skip_u30(argc+2)
        flags = u8()
        if flags & 8:
            for _ in range(u30()):
                u30()
                u8()
        if flags & 128:
            skip_u30(argc)
    for _ in range(u30()):
        u30()
        skip_u30(u30()*2)

    def traits():
        for _ in range(u30()):
            name, flags = u30(), u8()
            kind = flags & 15
            if kind in (0, 6):
                skip_u30(2)
                if u30():
                    u8()
            elif kind in (1, 2, 3, 4, 5):
                u30()
                value = u30()
                if kind <= 3:
                    yield names[name], value
            else:
                raise ValueError(f"Unknown trait kind {kind}")
            if flags & 64:
                skip_u30(u30())

    classes = u30()
    methods = set()
    for _ in range(classes):
        name = names[u30()]
        u30()
        if u8() & 8:
            u30()
        skip_u30(u30()+1)
        for method, index in traits():
            if name == target_class and method == target_method:
                methods.add(index)
    for _ in range(classes):
        u30()
        list(traits())
    for _ in range(u30()):
        u30()
        list(traits())
    for index in range(u30()):
        method = u30()
        skip_u30(4)
        take(u30())
        skip_u30(5*u30())
        list(traits())
        if method in methods:
            yield index


if __name__ == "__main__":
    path, target_class, target_method = sys.argv[1:]
    for raw in abc_blocks(Path(path).read_bytes()):
        for index in body_indices(raw, target_class, target_method):
            print(index)
