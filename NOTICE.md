# Notices and attribution

Storybook (https://github.com/Zexyen/storybook)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
version. This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the
implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
details. The full text is in `LICENSE`.

The runtime, the build tool and the launcher are [Affogato](https://github.com/Zexyen/Affogato), in `affogato/`. They come from
B2recomp (Copyright (C) 2026 K0NL, https://github.com/K0NL/B2recomp) and
[ssbu-recomp](https://github.com/Denkishi/ssbu-recomp) (Denkishi), and carry code of other projects:
[`affogato/NOTICE.md`](affogato/NOTICE.md) lists all of it, the third-party components a release has in it, and the tools used.
The files in `games/storybook/runtime` and `games/storybook/agbuild` started from Affogato's and are under the same licence.

| In this repository | Origin | Licence |
|---|---|---|
| `games/storybook/launcher/ui/fonts/Marcellus-Regular.ttf`, and `games/storybook/runtime/Marcellus-pcmenu.ttf` made from it | [Marcellus](https://fonts.google.com/specimen/Marcellus), by Astigmatic | SIL Open Font License 1.1 (`OFL-Marcellus.txt` beside it) |

## Not included

No code, data, assets, icons, fonts, firmware or keys of Nintendo, PlatinumGames or SEGA, and nothing generated from
them. Names of SDK functions and addresses used for interoperability appear in comments and in
`games/storybook/lifter/sdklift_roots.txt`. `games/storybook/agbuild/mod.rs` holds SHA-256 hashes and sizes of the supported
version's files, to check a player's dump before building.
