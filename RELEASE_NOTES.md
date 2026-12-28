# 1.0.0

The Sekiro patcher moved here from [MemoryFatigue](https://github.com/jwhutchison/MemoryFatigue). The options are the same,
so you can replace the file and keep your launch options.

Download `sekiropatcher`, make it executable with `chmod +x`, and see the
[README](https://github.com/jwhutchison/linux-game-patchers/blob/main/sekiro/README.md) for how to use it. It is a single
file without dependencies, for any 64-bit x86 Linux.

All options were tested in the current version of the game on Steam. After using `--resolution`, select the new resolution in
the settings of the game.

## Changes since MemoryFatigue 2.1.0

- If anything that you asked for doesn't fit the game, nothing is changed. Before, some of it could be
- It waits until the code of the game is unpacked, so `--delay` should rarely be needed
- It checks that the values it replaces make sense, and refuses if a pattern is found more than once
- `--check` only checks if everything fits
- Mistakes in options, like `3440x1440p`, are errors

Back up your saves, and don't use this while playing online. Please read the
[disclaimer](https://github.com/jwhutchison/linux-game-patchers#disclaimer) first.
