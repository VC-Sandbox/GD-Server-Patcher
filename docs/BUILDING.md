# Building

You need Python 3 and `i686-w64-mingw32-gcc` (package `gcc-mingw-w64-i686` on Debian and Ubuntu).

**The network code:** recompiles `src/net22.c` for the version of the given exe and updates its `net22-*` files:

```bash
python3 patch.py --rebuild "path/to/GeometryDash.exe"
```

**The Geode mod:** writes `dist/vc-sandbox.server-patcher.geode`:

```bash
geode-mod/build.sh
```

**The programs** are made with PyInstaller. For Linux (made with 6.22.3):

```bash
pyinstaller -F --noupx --console -n gd-server-patcher-linux $(for f in net22-*; do echo --add-data $f:.; done) patch.py
```

Unused modules can be left out with `--exclude-module`: `ssl`, `_ssl`, `socket`, `_socket`, `unittest`, `pydoc`, `tkinter`,
`bz2`, `_bz2`, `lzma`, `_lzma`, and on Windows also `_hashlib`, `select`, `selectors`.

The Windows one uses 32-bit Python 3.4.4 and PyInstaller 3.4, the last versions for XP, with `;` instead of `:` in
`--add-data`. If you build it under Wine, check that the bundled `msvcr100.dll` is the one from the Python installer and
not Wine's own.

`patch.py` has to keep working on Python 3.4, except for `--rebuild`.
