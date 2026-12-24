# How it works

## The patched exe

`patch.py` checks the SHA-256 of the exe, then adds one new section, `.net22`, with the compiled code of
[`src/net22.c`](../src/net22.c), and points a few places in the game at it:

| Place | Purpose |
|---|---|
| 3 calls to `setRequestData` | every request passes through here just before it is sent |
| 3 calls to `responseString` | every reply passes through here before the game reads it |
| 1 extra call | 2.1: the request of the level leaderboard; 2.0 and 1.9: the like dialog, to remember which level a comment belongs to |
| 2.0 and 1.9: the reply function of account requests | "Load" first asks where the saves are |
| 1.9: one call to `decompressString` | cloud saves are translated |

The addresses are in the version classes at the top of `patch.py`. Before changing a call, it checks that the old one is
there. The relocation table is extended too, so the exe still works when it is loaded at another address.

`net22-<version>.bin` is the compiled code for each version, and the `.json` next to it holds its address, the position
of the hook table and the relocations.

The Geode mod compiles the same `net22.c` with `MOD` defined and redirects the same calls in memory. If any place does
not hold the expected code (another version, or an already patched exe), it changes nothing.

## Requests

- `gameVersion`, `binaryVersion`, `udid`, `uuid` and `dvs` are sent as 2.209 sends them, over https.
- `gjp2` (a salted SHA-1 of the password) replaces `gjp` or the plain password.
- Level upload, download, search, daily level, profiles, scores and comments get the fields 2.209 sends. An unlisted
  2.1 level stays unlisted (2.2 uses another number for it).
- Messages use 2.209's new message request. It has no subject, so the subject becomes the first line of the message.

### 2.0 and 2.01

2.01 (2.011) runs the same code as 2.0 (2.001) here; only the addresses differ.

Requests go to the current file names, because the old ones are gone, and get the checksums 2.1 introduced for uploads,
downloads, comments, likes and ratings. Level comments and downloaded levels are turned back into the form 2.0 reads.

### 1.9 and 1.92

1.92 (1.920) runs the same code as 1.9 (1.900) here; only the addresses differ.

The same as 2.0, and texts are converted too, because 1.9 knows no encoded descriptions and comments:

- Characters its text display cannot handle are replaced (`<` becomes `(`, accented letters `?`).
- Cloud saves are translated to the long tags 1.9 needs (`<key>` instead of `<k>` and so on). Without that it crashes on
  any newer save.
