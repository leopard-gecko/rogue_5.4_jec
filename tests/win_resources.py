"""Verify embedded Windows resources without Windows or third-party modules."""
import argparse
import pathlib
import struct


def pe_resources(ex):
    """Return {(resource type, name, language): resource bytes}."""
    pe = struct.unpack_from("<I", ex, 0x3c)[0]
    assert ex[pe:pe+4] == b"PE\0\0"
    count = struct.unpack_from("<H", ex, pe+6)[0]
    optsize = struct.unpack_from("<H", ex, pe+20)[0]
    opt = pe+24
    magic = struct.unpack_from("<H", ex, opt)[0]
    assert magic in (0x10b, 0x20b)
    directory = opt+(112 if magic == 0x20b else 96)
    rva, size = struct.unpack_from("<II", ex, directory+16)
    assert rva and size
    sections = [struct.unpack_from("<IIII", ex, opt+optsize+40*i+8)
                for i in range(count)]

    def locate(addr, length):
        for vsize, va, rawsize, offset in sections:
            if va <= addr and addr+length <= va+rawsize:
                return offset+addr-va
        raise AssertionError("Resource address outside PE sections")

    base = locate(rva, size)
    resources = {}

    def walk(offset, path):
        assert offset+16 <= size and len(path) < 3
        named, ids = struct.unpack_from("<HH", ex, base+offset+12)
        for i in range(named+ids):
            name, child = struct.unpack_from("<II", ex, base+offset+16+8*i)
            if name & 0x80000000:
                continue  # Only numeric resources are used here.
            if child & 0x80000000:
                walk(child & 0x7fffffff, path+(name,))
            else:
                assert len(path) == 2 and child+16 <= size
                addr, length = struct.unpack_from("<II", ex, base+child)
                start = locate(addr, length)
                resources[path+(name,)] = ex[start:start+length]

    walk(0, ())
    return resources


def version_block(data, start=0):
    """Parse a VS_VERSION_INFO block, including its nested string tables."""
    length, value_length, value_type = struct.unpack_from("<HHH", data, start)
    end = start+length
    assert length >= 8 and end <= len(data)
    key_end = start+6
    while data[key_end:key_end+2] != b"\0\0":
        key_end += 2
        assert key_end+2 <= end
    key = data[start+6:key_end].decode("utf-16le")
    value_start = (key_end+2+3) & ~3
    value_end = value_start + value_length*(2 if value_type == 1 else 1)
    assert value_end <= end or value_length == 0
    value = data[value_start:value_end]
    if value_type == 1:
        value = value.decode("utf-16le").rstrip("\0")
    children = {}
    pos = (value_end+3) & ~3
    while pos+6 <= end:
        childkey, childvalue, descendants, pos = version_block(data, pos)
        children[childkey] = (childvalue, descendants)
        pos = (pos+3) & ~3
    return key, value, children, end


def verify_resources(ex, ico, program="rogue", wizard=False, original=False):
    resources = pe_resources(ex)

    def resource(kind, name):
        matches = [v for (t, n, lang), v in resources.items()
                   if t == kind and n == name]
        assert len(matches) == 1, (kind, name)
        return matches[0]

    group = resource(14, 1)
    header = struct.unpack_from("<HHH", ico)
    assert header == (0, 1, 7)
    assert struct.unpack_from("<HHH", group) == header
    assert len(group) == 6+14*header[2]
    sizes = set()
    for i in range(header[2]):
        w, h, colors, reserved, planes, bits, size, offset = struct.unpack_from(
            "<BBBBHHII", ico, 6+16*i)
        gw, gh, gc, gr, gp, gb, length, image_id = struct.unpack_from(
            "<BBBBHHIH", group, 6+14*i)
        assert (gw, gh, gc, gr, gp, gb, length) == (
            w, h, colors, reserved, planes, bits, size)
        assert resource(3, image_id) == ico[offset:offset+size]
        sizes.add((w or 256, h or 256))
    assert sizes == {(n,n) for n in (16,24,32,48,64,128,256)}
    assert len([k for k in resources if k[0] == 3]) == len(sizes)

    key, fixed, children, end = version_block(resource(16, 1))
    assert key == "VS_VERSION_INFO"
    fields = struct.unpack("<13I", fixed)
    assert fields[:6] == (0xfeef04bd, 0x10000, 0x50004, 0, 0x50004, 0)
    # Console executable, not DLL; fixed version fields are four integers.
    assert fields[8:11] == (0x40004, 1, 0)
    strings = children["StringFileInfo"][1]["040904B0"][1]
    expected = {
        "FileDescription": "Rogue 5.4 JEC" + (" (wizard)" if wizard else " (original settings)" if original else ""),
        "FileVersion": "5.4",
        "ProductVersion": "5.4",
        "ProductName": "Rogue",
        "InternalName": program,
        "OriginalFilename": program+".exe",
        "LegalCopyright": "See LICENSE.TXT",
    }
    for name, value in expected.items():
        assert strings[name][0] == value, (name, strings[name][0], value)
    assert children["VarFileInfo"][1]["Translation"][0] == struct.pack("<HH",0x409,1200)
    print("PASS: 7 embedded icon sizes and Windows 5.4 executable metadata", program,
          "(wizard)" if wizard else "(original settings)" if original else "(normal)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=pathlib.Path)
    parser.add_argument("--icon", type=pathlib.Path,
                        default=pathlib.Path(__file__).resolve().parents[1]/"windows/rogue.ico")
    parser.add_argument("--wizard", action="store_true")
    parser.add_argument("--original", action="store_true")
    args = parser.parse_args()
    verify_resources(args.exe.read_bytes(), args.icon.read_bytes(), args.exe.stem, args.wizard, args.original)
