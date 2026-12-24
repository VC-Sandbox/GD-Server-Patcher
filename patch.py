#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Patch Geometry Dash 2.113, 2.11, 2.01, 2.0, 1.92 or 1.9 (Windows) to send 2.209-style server requests.

  patch.py ["path/to/GeometryDash.exe"] [-o out.exe] [--allow-cloud-save] [--rebuild]

Without a path it uses the GeometryDash.exe next to this program or in the current folder.
Writes a new file and never changes the input. Uses the prebuilt net22-*.bin;
--rebuild compiles src/net22.c (needs i686-w64-mingw32-gcc).
"""
import argparse, hashlib, io, json, os, struct, subprocess, sys, tempfile

BASE = 0x400000
FROZEN = getattr(sys, 'frozen', False)                    # packaged with PyInstaller
HERE = sys._MEIPASS if FROZEN else os.path.dirname(os.path.abspath(__file__))
PROGRAM_DIR = os.path.dirname(os.path.abspath(sys.executable if FROZEN else __file__))


class V211:                                               # binaryVersion 34, the update before 2.113
    name = '2.11'
    sha = '1a91e60510b8c6a5e113b9c089e3020fe71a13b7513392a09f84d3588dbf9c38'
    flags = []
    suffix = ''
    syms = dict(iat_new=0x6810a4, iat_delete=0x6810a8, iat_rand=0x68115c, iat_filetime=0x681048,
                iat_setUrl=0x681234, iat_setRequestData=0x681230,
                gameManager=0x4c4440, accountManager=0x507690, sendRequest=0x49f5d0, responseString=0x425ea0)
    request_sites = (0x49f6e9, 0x5077e8, 0x5939a9)        # call ds:[setRequestData]
    response_sites = (0x49f7e9, 0x5078e9, 0x593aa9)       # call responseString
    extra_site = (0x4af089, 0x49f5d0)                     # the sender call in getGJLevelScores211
    callback_site = None
    section = 0x68e000                                    # room for added relocations before it
    cloud_save = True


class V2113(V211):                                        # binaryVersion 35
    name = '2.113'
    sha = 'e1a5cb04beae1c0e7a1097440c3fa780756cda65825d5fbf2b1620a33112e6e9'
    syms = dict(iat_new=0x6820a4, iat_delete=0x6820a8, iat_rand=0x68215c, iat_filetime=0x682048,
                iat_setUrl=0x682234, iat_setRequestData=0x682230,
                gameManager=0x4c4a50, accountManager=0x507d50, sendRequest=0x49f8e0, responseString=0x425ea0)
    request_sites = (0x49f9f9, 0x507ea8, 0x5946e9)
    response_sites = (0x49faf9, 0x507fa9, 0x5947e9)
    extra_site = (0x4af3a9, 0x49f8e0)
    section = 0x68f000


class V20:
    name = '2.0'
    sha = 'b39bae3a2ec7680a672b3cfba574114832182520c98b9d7db419f640783318a7'
    flags = ['-DGD20']
    suffix = '-2.0'
    syms = dict(iat_new=0x5b216c, iat_delete=0x5b20a4, iat_rand=0x5b2150, iat_filetime=0x5b2048,
                iat_setUrl=0x5b2214, iat_setRequestData=0x5b2210,
                gameManager=0x497500, accountManager=0x4b7c20, responseString=0x422250,
                sendAccount=0x4b7ca0, accountCallback=0x4b7e10, likeLayer=0x50ffc0)
    request_sites = (0x47dd39, 0x4b7d6f, 0x518b99)
    response_sites = (0x47de39, 0x4b7e69, 0x518c99)
    extra_site = (0x44cd4c, 0x50ffc0)                     # the like dialog of a level comment
    callback_site = (0x4b7d20, 0x4b7e10)                  # reply function of account requests
    section = 0x613000
    cloud_save = False


class V201(V20):                                          # 2.011, exe of 24 September 2015; same code and data layout, moved
    name = '2.01'
    sha = '59ffa979e71f1533b0ef7a6c1554dd3f242c9509f0552a441b28f5ccbafe3ebd'
    sha_4gb = 'f56992671d739aff6bf6b9d9039474130814595bb63544cc0294467cab1f5c5d'   # after the "4GB patch": only header bytes differ
    suffix = '-2.01'
    syms = dict(iat_new=0x5be16c, iat_delete=0x5be0a4, iat_rand=0x5be150, iat_filetime=0x5be048,
                iat_setUrl=0x5be214, iat_setRequestData=0x5be210,
                gameManager=0x49ac40, accountManager=0x4bd5a0, responseString=0x422390,
                sendAccount=0x4bd620, accountCallback=0x4bd790, likeLayer=0x5180c0)
    request_sites = (0x47e969, 0x4bd6ef, 0x5211c9)
    response_sites = (0x47ea69, 0x4bd7e9, 0x5212c9)
    extra_site = (0x44d41c, 0x5180c0)
    callback_site = (0x4bd6a0, 0x4bd790)
    section = 0x621000


class V19:
    name = '1.9'
    sha = 'c159743d8ec97ee16764e58d629ec634ce0d61cbfe4cfd1855ef64fdcb6ddffa'
    flags = ['-DGD20', '-DGD19']
    suffix = '-1.9'
    syms = dict(iat_new=0x50d0a0, iat_delete=0x50d0b4, iat_rand=0x50d150, iat_filetime=0x50d044,
                iat_setUrl=0x50d20c, iat_setRequestData=0x50d208,
                gameManager=0x466170, accountManager=0x479250, responseString=0x418140,
                sendAccount=0x4792d0, accountCallback=0x479440, likeLayer=0x4a9ff0,
                iat_decompress=0x50d6dc)
    request_sites = (0x4552c9, 0x47939f, 0x4b0529)
    response_sites = (0x4553c9, 0x479499, 0x4b0629)
    extra_site = (0x434e55, 0x4a9ff0)
    callback_site = (0x479350, 0x479440)
    save_site = 0x4194d9                                  # call ds:[decompressString], only for cloud saves
    section = 0x3af000
    cloud_save = False


class V192(V19):                                          # 1.920, exe of 20 January 2015; same code and data layout, moved
    name = '1.92'
    sha = '9c52c2a88f891d4283431b95b30e6107eeb5ddc5defbc0c6470d80c6692df3a8'
    suffix = '-1.92'
    syms = dict(iat_new=0x50f16c, iat_delete=0x50f0a4, iat_rand=0x50f150, iat_filetime=0x50f048,
                iat_setUrl=0x50f218, iat_setRequestData=0x50f214,
                gameManager=0x4667d0, accountManager=0x479a80, responseString=0x418280,
                sendAccount=0x479b00, accountCallback=0x479c70, likeLayer=0x4aaa30,
                iat_decompress=0x50f6dc)
    request_sites = (0x455989, 0x479bcf, 0x4b0f99)
    response_sites = (0x455a89, 0x479cc9, 0x4b1099)
    extra_site = (0x4350c5, 0x4aaa30)
    callback_site = (0x479b80, 0x479c70)
    save_site = 0x419619
    section = 0x543000


VERSIONS = (V2113, V211, V201, V20, V192, V19)
up = lambda v, a: (v + a - 1) & -a


def build(ver):
    """link at va and at va+0x10000 (exe symbols moved too): dwords that move are the relocations"""
    out, va, SYMS = [], BASE + ver.section, ver.syms
    with tempfile.TemporaryDirectory() as t:
        o = os.path.join(t, 'n.o')
        subprocess.run(['i686-w64-mingw32-gcc', '-c', '-Os', '-ffreestanding', '-fno-builtin', '-fno-stack-protector',
                        '-fno-asynchronous-unwind-tables', '-fno-ident', '-mno-sse', '-mno-stack-arg-probe', '-Wall'] + ver.flags + ['-o', o, os.path.join(HERE, 'src', 'net22.c')], check=True)
        libgcc = subprocess.run(['i686-w64-mingw32-gcc', '-print-libgcc-file-name'], capture_output=True, text=True, check=True).stdout.strip()
        ld = os.path.join(t, 'l.ld')
        with open(ld, 'w') as f:
            f.write('SECTIONS { .all BASEADDR : { KEEP(*(.rdata$hooks)) *(.text*) *(.rdata*) *(.data*) *(.bss*) *(COMMON) } /DISCARD/ : { *(*) } }')
        for d in (0, 0x10000):
            e, b = os.path.join(t, 'n.exe'), os.path.join(t, 'n.bin')
            script = os.path.join(t, 'l%d.ld' % d)
            with open(ld) as f, open(script, 'w') as g:
                g.write(f.read().replace('BASEADDR', hex(va + d)))
            defs = ['--defsym=_%s=%#x' % (k, v + d) for k, v in SYMS.items()]
            subprocess.run(['i686-w64-mingw32-ld', '-T', script, '--image-base', '0', '--no-dynamicbase', '-e', '0', '-o', e, o, libgcc] + defs, check=True)
            subprocess.run(['i686-w64-mingw32-objcopy', '-O', 'binary', '--set-section-flags', '.all=alloc,load,contents', e, b], check=True)
            nm = subprocess.run(['i686-w64-mingw32-nm', e], capture_output=True, text=True, check=True).stdout
            sym = {l.split()[2]: int(l.split()[0], 16) for l in nm.splitlines() if len(l.split()) == 3}
            with open(b, 'rb') as f:
                out.append(f.read())
    a, b = out
    assert len(a) == len(b)
    rel, i = [], 0
    while i < len(a):
        if a[i] != b[i]:                                  # +0x10000 first shows in the third byte of a dword
            rel.append(i - 2); i += 2
        else:
            i += 1
    chk = bytearray(a)
    for r in rel:
        struct.pack_into('<I', chk, r, struct.unpack_from('<I', a, r)[0] + 0x10000)
    assert bytes(chk) == b, 'relocation scan incomplete'
    return a, rel, sym['_hooks'] - (va + 0x10000)


def find_game():
    for folder in (PROGRAM_DIR, os.getcwd()):
        p = os.path.join(folder, 'GeometryDash.exe')
        if os.path.isfile(p):
            return p
    sys.exit('GeometryDash.exe was not found. Put this program in the Geometry Dash folder (2.1, 2.0 or 1.9),\n'
             'or drag GeometryDash.exe onto it.')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('exe', nargs='?'); ap.add_argument('-o', '--out')
    ap.add_argument('--allow-cloud-save', action='store_true', help='let 2.113 overwrite the cloud save of the account')
    ap.add_argument('--rebuild', action='store_true')
    a = ap.parse_args()
    if a.rebuild and FROZEN:
        sys.exit('--rebuild only works with patch.py and its source.')
    a.exe = a.exe or find_game()
    with open(a.exe, 'rb') as f:
        d = bytearray(f.read())
    sha = hashlib.sha256(d).hexdigest()
    ver = next((v for v in VERSIONS if sha in (v.sha, getattr(v, 'sha_4gb', None))), None)
    if ver is None:
        sys.exit('This is not an unmodified GeometryDash.exe this patch was made for (2.113, 2.11, 2.01, 2.0, 1.92 or 1.9); nothing written.')
    if a.allow_cloud_save and not ver.cloud_save:
        sys.exit('--allow-cloud-save is only possible with 2.1; nothing written.')
    # the game names its save folder after the exe: every version needs its own, older ones damage or crash on newer saves
    out = a.out or os.path.join(os.path.dirname(os.path.abspath(a.exe)), 'GeometryDash-net22%s.exe' % ver.suffix)
    if os.path.exists(out) and os.path.samefile(out, a.exe):
        sys.exit('Output would replace the input; choose another name.')

    pe = struct.unpack_from('<I', d, 0x3c)[0]; opt = pe + 24
    n = struct.unpack_from('<H', d, pe + 6)[0]; tab = opt + struct.unpack_from('<H', d, pe + 20)[0]
    sect = [struct.unpack_from('<8sIIII', d, tab + 40 * i) for i in range(n)]
    ri = [x[0] for x in sect].index(b'.reloc\0\0'); r = tab + 40 * ri
    rva, rrs, rro = sect[ri][2:]
    rsize = struct.unpack_from('<I', d, opt + 96 + 5 * 8 + 4)[0]
    new = ver.section
    bp = os.path.join(HERE, 'net22-%s.bin' % ver.name); jp = bp[:-4] + '.json'
    if a.rebuild:
        code, rel, hooks = build(ver)
        with open(bp, 'wb') as f: f.write(code)
        with open(jp, 'w') as f: json.dump({'va': BASE + new, 'hooks': hooks, 'relocs': rel}, f)
    with open(bp, 'rb') as f: code = bytearray(f.read())
    with open(jp) as f: j = json.load(f)
    assert j['va'] == BASE + new
    va, rel, hooks = j['va'], j['relocs'], j['hooks']
    h_req, h_resp, h_extra, flag, h_callback = struct.unpack_from('<5I', code, hooks)
    if a.allow_cloud_save:
        code[flag - va] = 1

    off = lambda v: v - 0x401000 + 0x400
    for s in ver.request_sites:                           # keep "call ds:[x]", so the existing relocation stays right
        assert d[off(s):off(s) + 6] == b'\xff\x15' + struct.pack('<I', ver.syms['iat_setRequestData'])
        struct.pack_into('<I', d, off(s) + 2, va + hooks)
    s = getattr(ver, 'save_site', None)
    if s:
        assert d[off(s):off(s) + 6] == b'\xff\x15' + struct.pack('<I', ver.syms['iat_decompress'])
        struct.pack_into('<I', d, off(s) + 2, va + hooks + 20)
    calls = [(s, ver.syms['responseString'], h_resp) for s in ver.response_sites] + [ver.extra_site + (h_extra,)]
    for s, old, t in calls:
        assert d[off(s)] == 0xe8 and struct.unpack_from('<i', d, off(s) + 1)[0] == old - s - 5
        struct.pack_into('<i', d, off(s) + 1, t - s - 5)
    if ver.callback_site:
        s, old = ver.callback_site
        assert struct.unpack_from('<I', d, off(s))[0] == old
        struct.pack_into('<I', d, off(s), h_callback)

    blocks = b''
    for page in sorted({x & ~0xfff for x in rel}):
        e = [0x3000 | (x & 0xfff) for x in rel if x & ~0xfff == page]
        e += [0] * (len(e) & 1)
        blocks += struct.pack('<II', new + page, 8 + 2 * len(e)) + struct.pack('<%dH' % len(e), *e)
    relocs = bytes(d[rro:rro + rsize]) + blocks
    if ri == n - 1:                                       # .reloc is last: extend it
        assert rro + rrs == len(d) and rsize % 4 == 0 and rva + len(relocs) <= new
        d[rro:] = relocs + bytes(up(len(relocs), 0x200) - len(relocs))
        # Windows wants no gap between sections, so .reloc reaches up to the new one
        struct.pack_into('<II', d, r + 8, new - rva, rva); struct.pack_into('<I', d, r + 16, len(d) - rro)
    else:                                                 # 2.0: something follows it, so the new section has its own copy
        last = sect[-1]
        assert up(last[2] + last[1], 0x1000) == new and last[4] + last[3] == len(d) and rsize % 4 == 0
        code += bytes(up(len(code), 16) - len(code))
        struct.pack_into('<I', d, opt + 96 + 5 * 8, new + len(code))
        code += relocs
    struct.pack_into('<I', d, opt + 96 + 5 * 8 + 4, len(relocs))

    raw = bytes(code) + bytes(up(len(code), 0x200) - len(code))
    s = tab + 40 * n
    assert s + 40 <= 0x400 and not any(d[s:s + 40])
    d[s:s + 40] = struct.pack('<8sIIIIIIHHI', b'.net22', len(code), new, len(raw), len(d), 0, 0, 0, 0, 0xE0000060)
    struct.pack_into('<H', d, pe + 6, n + 1)
    struct.pack_into('<I', d, opt + 56, up(new + len(code), 0x1000))   # SizeOfImage
    d += raw
    with open(out, 'wb') as f:
        f.write(d)
    print('Geometry Dash %s, written: %s' % (ver.name, out))
    print('cloud save:', 'ALLOWED' if a.allow_cloud_save else 'blocked')


if __name__ == '__main__':
    code = 0
    if sys.stdout:                                        # folder names the console cannot show (runs on Python 3.4)
        sys.stdout = io.TextIOWrapper(sys.stdout.buffer, sys.stdout.encoding, 'backslashreplace', line_buffering=True)
    try:
        main()
    except SystemExit as e:
        if isinstance(e.code, str):
            print(e.code); code = 1
        else:
            code = e.code or 0
    except OSError as e:
        print('Could not read or write a file:', e); code = 1
    # started by double-click or drag and drop: keep the window open
    if FROZEN and os.name == 'nt' and len(sys.argv) <= 2 and sys.stdin and sys.stdin.isatty():
        try:
            input('\nPress Enter to close.')
        except EOFError:                                  # no keyboard, e.g. run from a script
            pass
    sys.exit(code)
