# GD Server Patcher

Lets old Windows versions of Geometry Dash talk to the current game servers again. It makes **2.113, 2.11, 2.01, 2.0,
1.92 and 1.9** send their requests the way 2.209 does, and translates the replies the older ones can no longer read. The game
itself (editor, physics, menus) stays the old version.

No game files are included. You need your own copy of the game.

> **Use it at your own risk, and try it with a spare account first.** This gets around a block on old versions that the
> server's owner set on purpose. It was tested against a local stand-in server, and without an account on the real
> one; logging in to the real server has not been tested. This is a fan project and has nothing to do with RobTop Games.

## Download

Get the file for your system from the [latest release](../../releases/latest):

| File | For |
|---|---|
| `gd-server-patcher-windows.exe` | Windows XP or later |
| `gd-server-patcher-linux` | 64-bit Linux |
| `vc-sandbox.server-patcher.geode` | 2.113 with Geode 1.3.x (nothing else needed) |

## Use

**Windows:** drag `GeometryDash.exe` onto the program, or put the program in the game folder and double-click it.

**Linux:** put the program in the game folder, open a terminal there and run:

```bash
chmod +x gd-server-patcher-linux && ./gd-server-patcher-linux
```

It recognises the game version and writes a new exe next to the original, which is not changed. Start the new file to play:

| Version | New file |
|---|---|
| 2.113, 2.11 | `GeometryDash-net22.exe` |
| 2.01 | `GeometryDash-net22-2.01.exe` |
| 2.0 | `GeometryDash-net22-2.0.exe` |
| 1.92 | `GeometryDash-net22-1.92.exe` |
| 1.9 (1.900) | `GeometryDash-net22-1.9.exe` |

To undo, delete the new file.

**Geode mod:** copy the `.geode` file into `geode/mods` in the game folder and start the normal `GeometryDash.exe`. It
does the same in memory only. Use the mod or the patched exe, not both. Tested with Geode 1.3.10. The mod is
only for 2.113; for 1.92 with Geode, use the patched exe, which loads Geode as well.

### Your save

The game names its save folder after the exe, so the patched exe starts with an empty save, for example in
`%LOCALAPPDATA%\GeometryDash-net22-2.0`. To keep your progress, copy the files there from the folder your old exe used
(normally `%LOCALAPPDATA%\GeometryDash`), but only if that save was last used by the **same** game version.

**Do not rename the patched exe.** Versions that share a save folder damage each other's saves, and 1.9 crashes on
newer ones.

### "This is not an unmodified GeometryDash.exe"

Only these exact files are accepted, so that nothing is ever changed in the wrong place:

| Version | SHA-256 of GeometryDash.exe |
|---|---|
| 2.113 (6,854,144 bytes) | `e1a5cb04beae1c0e7a1097440c3fa780756cda65825d5fbf2b1620a33112e6e9` |
| 2.11 (6,849,024 bytes) | `1a91e60510b8c6a5e113b9c089e3020fe71a13b7513392a09f84d3588dbf9c38` |
| 2.01 (2.011, exe of 24 September 2015, 6,404,608 bytes) | `59ffa979e71f1533b0ef7a6c1554dd3f242c9509f0552a441b28f5ccbafe3ebd` |
| 2.01 after the "4GB patch" | `f56992671d739aff6bf6b9d9039474130814595bb63544cc0294467cab1f5c5d` |
| 2.0 (2.001, exe of 27 August 2015) | `b39bae3a2ec7680a672b3cfba574114832182520c98b9d7db419f640783318a7` |
| 1.92 (exe of 20 January 2015, 5,494,784 bytes) | `9c52c2a88f891d4283431b95b30e6107eeb5ddc5defbc0c6470d80c6692df3a8` |
| 1.9 (1.900, exe of 21 December 2014) | `c159743d8ec97ee16764e58d629ec634ce0d61cbfe4cfd1855ef64fdcb6ddffa` |

The 1.92 file comes from a private server's client. An exe of 1.92 from Steam has not been checked and may have another
SHA-256; then it is refused. 1.91 is not supported.

### Antivirus warnings

The programs are not signed, so Windows or an antivirus may warn about them. They are `patch.py` packed together with
Python. You can run the script itself instead, with Python 3.4 or later:

```bash
python3 patch.py "path/to/GeometryDash.exe"
```

## What is blocked, to protect the account's 2.2 data

- **Cloud save ("Save"):** the old version would replace the whole cloud save. The game shows a failure.
  `--allow-cloud-save` turns it on for 2.1 (not in the mod); only use that for an account without 2.2 progress. It stays
  off for 2.01, 2.0, 1.92 and 1.9, which also put the plain password into the save.
- **Account settings** (message and friend settings, social links): change them in 2.2.
- **The automatic stats upload** while logged in: the old version sends the stars, icons etc. of its own save. The patch
  reads the profile instead, so leaderboard stats are only updated by 2.2.

## Limits

- Registering a new account needs a step the old versions do not have.
- Each version only opens levels of its own time ("NA" or "Please update"). [NA Bypass](https://github.com/VC-Sandbox/NA-Bypass)
  removes that (not checked with 1.92). Levels uploaded with this patch are sent as 2.2 levels.
- 2.209 shows new messages as threads and keeps the list the old versions use under "Old Messages", so new messages may
  be missing.
- 1.9 and 1.92 have accounts, but no messages, profiles or friends. The "Rate Difficulty" button does nothing: the
  server page for it is gone. The "Top Week" leaderboard may stay empty.
- "Load" in 2.01, 2.0, 1.92 and 1.9 drops data those versions do not know, but only in the local save of the patched exe.
- If the game was opened with a save written by 2.2, log in again once: that save has no password for old versions.
- Only Wine was used for testing, not real Windows. 1.92 was only tested against the local stand-in server.
- 2.01 was only tested with a program that runs its patched request and reply code. It has not been played yet.

## More

- [How it works](docs/HOW-IT-WORKS.md)
- [Building](docs/BUILDING.md)

## Other Geometry Dash projects

- [NA Bypass](https://github.com/VC-Sandbox/NA-Bypass): opens newer levels in 1.9, 2.0 and 2.1
- [2.2 Scaling Fix](https://github.com/VC-Sandbox/2.2-Scaling-Fix): shows scaled objects of 2.2 levels correctly in 2.1
- [tBot Deluxe offline](https://github.com/VC-Sandbox/tbot-deluxe-offline): tBot 4.20 Deluxe for 2.113 with Geode, and documentation of how tBot works

## Licence

[GPL-3.0](LICENSE). The ready-made programs also contain Python and the PyInstaller starter under their own licences;
the Windows one includes `msvcr100.dll`, Microsoft's C runtime, unchanged from the official Python 3.4.4 installer. The
GPL does not cover those parts.
