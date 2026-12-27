# Shooting Love 202X

A Dreamcast disc with **Exzeal** (from *Shooting Love 2007*, Triangle Service's NAOMI arcade release) and
**Trizeal** (Dreamcast) behind one boot menu. You build the disc yourself from your own copies of the games:
this kit contains no game data.

## What you need

| File | What it is |
|---|---|
| `sl2007.zip` | MAME set *Shooting Love 2007* (NAOMI), with `fpr-24413.ic8`, `fpr-24414.ic9`, `fpr-24415.ic10`, `fpr-24416.ic11`. A zip that contains `sl2007.zip` also works. |
| `naomi.zip` | MAME NAOMI BIOS set (any one with an `epr-21576*.ic27`). |
| Trizeal | Your *Trizeal* (Japan, T47901M) Dreamcast disc image: a `.cdi`, a GDI's `track03.bin`, or a zip holding one. |
| Python 3.8 or newer | Windows: install from python.org (tick "Add Python to PATH"). |

## Build it

**Windows:** put the three game files in this folder and double-click **`Build Shooting Love 202X.bat`**.

**Any system:**

    python3 build_202x.py
    python3 build_202x.py --sl2007 sl2007.zip --bios naomi.zip --trizeal "Trizeal.cdi" --out "Shooting Love 202X"

Without options it looks for the files next to the script. The finished disc is in the `Shooting Love 202X`
folder: open `disc.gdi` in your emulator, or copy the folder to a GDEMU/MODE SD card. Keep the four files together.
The build needs about 1.5 GB of free space while it runs; the disc itself is about 640 MB.

## The menu

| | |
|---|---|
| **EXZEAL / SHMUPS SKILL TEST** | Starts Shooting Love 2007 (pick Exzeal or the Shmups Skill Test on its title screen) |
| **TRIZEAL** | Starts Trizeal |
| **SCREEN** | HORIZONTAL (default): Exzeal upright on a normal TV, black bars left and right. VERTICAL: the original picture, for a TV turned on its side |
| **FREE PLAY** | ON (default) or OFF |

Up/Down choose, Left/Right change, A or Start play.

**Exzeal controls:** stick or d-pad to move, A shot, B / X / Y buttons 2-4, Start, L trigger inserts a coin (when
free play is off).

## Notes

- Tested in Flycast. Real hardware has not been tested yet; reports welcome.
- How it works: a small loader replaces Trizeal's boot program. For Exzeal it loads the arcade program from the
  disc and patches the few places that touch NAOMI-only hardware (cart reads become GD-ROM reads, the JVS I/O board
  becomes the Dreamcast pad, free play is set in the game settings). Horizontal mode turns every screen position the
  game sends to the graphics chip a quarter turn, so it costs nothing extra. For Trizeal it simply boots the original
  program. Source: `src/loader` (the loader, menu and shims, built with `sh-elf-gcc`: run `python3 ../tools/gen_assets.py assets.h` then `make`) and `src/tools/gen_assets.py` (menu picture and font).
- Thanks to CaptainKoffski's naomi2dreamcast research and naomi-dc-port-kit (MIT), which pointed the way.

Shooting Love 2007, Exzeal and Trizeal are Triangle Service titles. This is an unofficial fan project, not affiliated
with Triangle Service or Sega. You need your own copies of the games.

## License

The kit and its source are MIT licensed (see `LICENSE`). The games themselves are not part of this project.
