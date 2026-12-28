# Sekiro: Shadows Die Twice

```
/path/to/sekiropatcher --fps 120 --resolution 3440x1440 --autoloot & %command%
```

With a mod loader that uses `dinput8.dll`:

```
/path/to/sekiropatcher --fps 120 & WINEDLLOVERRIDES=dinput8=n,b %command%
```

| Option | |
|---|---|
| `-f`, `--fps` | Maximum frame rate, from 30 to 300 |
| `-r`, `--resolution` | Replaces 1920x1080, or 1280x720 if the width is less than 1920. Then choose that one in the settings of the game. Also works for ultrawide |
| `-c`, `--no-camera-reset` | Don't move the camera to the center when locking on without a target |
| `-a`, `--autoloot` | Pick up loot without holding the button |

If the game doesn't start or the patcher can't find something, try a higher `--delay`, like `--delay 5000`.

To change `--resolution` or `--autoloot` after they were applied, restart the game first.

The patches are from [SekiroFpsUnlockAndMore](https://github.com/uberhalit/SekiroFpsUnlockAndMore) and
[sekirofpsunlock](https://github.com/Lahvuun/sekirofpsunlock).
