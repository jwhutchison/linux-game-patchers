# Linux Game Patchers

Small patchers for Windows games that run on Linux with Proton or Wine, for things like a higher frame rate or
ultrawide resolutions. Each one is a single file without dependencies, for any 64-bit x86 Linux.

They change the game in memory while it runs, so no game files are changed, and everything is back to normal after
restarting the game. Made with [MemoryFatigue](https://github.com/jwhutchison/MemoryFatigue).

| Game | Patcher | |
|---|---|---|
| Sekiro: Shadows Die Twice | [`sekiropatcher`](sekiro/README.md) | Frame rate, resolution, autoloot, no camera reset |

## Disclaimer

> [!CAUTION]
> These change the memory of running games. That can crash them, corrupt saves, and **get your accounts banned**. Back up
> your saves, and use this at your own risk.

**Bans.** Don't use this while playing online, or with anti-cheat software. These patchers don't try to hide, and playing
offline helps but isn't a guarantee.

**No warranty, no liability.** This software is provided "as is", without warranty of any kind. To the fullest extent the
law allows, its authors, maintainers and contributors are not liable for any claim, damage or loss that comes from using
it. That includes lost saves, and suspended or banned accounts, along with anything bought or earned on them. You have to
make sure that you are allowed to use this, under the law where you live and the terms of the game.

This project isn't affiliated with the makers of any of these games. See [LICENSE](LICENSE) for the license, which also
applies.

## Use

Download the patcher from the [releases](https://github.com/jwhutchison/linux-game-patchers/releases), and make it
executable with `chmod +x`. Then put it in the launch options of the game in Steam, before `%command%`:

```
/path/to/sekiropatcher --fps 120 & %command%
```

It waits for the game to start, patches it, and exits. You can also run it in a terminal while the game runs.

- If anything that you asked for doesn't fit the game, **nothing is changed**, and it says what the problem is
- `--check` only checks if everything fits
- `--verbose` shows what it does
- `--help` shows all options

## Building

Needs CMake 3.28 and GCC 14 or later.

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build -j --output-on-failure
```

Use `-DPATCHERS_STATIC=ON` for files that run on any distribution. The tests use a dummy process, and not a game.

To add a game, make a folder with a `main.cpp` like the one for Sekiro, and add it to `CMakeLists.txt` with
`add_patcher`. The code in `common` waits for the game, finds patterns, and applies everything or nothing.

To make a release, change the version in `CMakeLists.txt`, write `RELEASE_NOTES.md`, and push a tag with the same version,
like `v1.0.0`. CI adds the files to a draft release.

## Credits

See [THIRD_PARTY.md](THIRD_PARTY.md).
