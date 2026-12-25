# Daikoukai Jidai III: Costa del Sol (PC, Windows 95) — English Translation

A fan translation of **Daikoukai Jidai III: Costa del Sol** (大航海時代III, Koei; Windows 95 version, 1996)
into English. It is the third game of the series known in the West as *Uncharted Waters*: from 1480
on you sail for Portugal or Spain, find sponsors, follow hints from libraries and taverns to
discoveries all over the world, trade, fight at sea and on land, marry, and hand your adventure on
to your children. The game was only released in Japan.

> **This is a full machine translation.** The game's text was translated from Japanese by an AI
> model, not by a human translator, and it has not been proofread by a fluent Japanese speaker.
> Expect occasional mistranslations, awkward phrasing and inconsistent terms. Corrections are
> welcome.

> **This is a beta.** All of the game's text is in English, but the game has not been played
> through. The main windows and scenes were looked at one by one: towns, trade, ships, sailing,
> battles, duels, contracts, family, the mini games. Most single quests and discoveries, the later
> story and the endings have not been seen. Expect some text that is squeezed, cut short or
> wrapped oddly there.

> **Start a new game.** Names of people and groups are stored in the saved game, so a game saved
> with the Japanese version keeps Japanese names.

This repository contains the English text and the tools that build the patch. It does **not**
contain the game or any of its data — you need your own copy of the game.

## Screenshots

| | | |
|:-:|:-:|:-:|
| ![Dialogue](docs/screenshots/01_dialogue.png) | ![Refitting a ship](docs/screenshots/02_refit.png) | ![Trading post](docs/screenshots/03_buying.png) |
| Dialogue | Refitting a ship | Trading post |
| ![A contract](docs/screenshots/04_contract.png) | ![Encyclopedia](docs/screenshots/05_encyclopedia.png) | ![At sea](docs/screenshots/06_sea.png) |
| A contract | Encyclopedia | At sea |
| ![Land battle](docs/screenshots/07_land_battle.png) | ![Duel](docs/screenshots/08_duel.png) | |
| Land battle | Duel | |

## What's translated

- All story, quest and discovery texts, hints and rumors
- The program's own text: talk in the towns, menus, windows, lists, labels, messages
- Ports, people, goods, ships, items, books, and the encyclopedia
- The help file with its index and contents, and most of its pictures
- A proportional English font with word wrap in messages and descriptions; you can type names in
  Latin letters

The patch also gets the game running on systems it was not made for: it no longer needs a
256-color desktop (it draws through its own small DirectDraw replacement, in a window), and a bug
that could crash the game when a button is pressed is fixed.

Not translated: the title logo and the movies.

## Known issues

- **Not tested on a real Windows system**, only under Wine on Linux.
- Only the 640x480 screen size was tested, not 800x592.
- The help is in the old WinHelp format. Windows Vista and later come without a viewer for it, so
  the help may not open there. The Japanese help has the same problem.
- Lists have little room, so some words in them are short forms: Wt. (weight), Vol. (volume),
  Durab. (durability), Propul. (propulsion), Adv. (advance).
- Buttons that Windows itself draws are in the language of your Windows.

Bug reports with a screenshot and where it happened are welcome.

## Installing (players)

The patch is made for **version 1.2** of the Windows version (`CDS95.EXE`, 1,553,408 bytes). With
another release the game stays in Japanese.

1. Install the game from your disc.
2. Open the game folder (the one with `CDS95.EXE`) and **rename `KOEIDSND.DLL` to
   `KOEIDSNJ.DLL`**. Don't skip this: it holds the game's sound effects, and the game does not
   start without it. When updating from an older version of this patch, `KOEIDSNJ.DLL` is already
   there: skip this step.
3. Copy `KOEIDSND.DLL` and `CDS95EN.PAK` from the zip into the game folder.
4. Start the game as usual, with the disc in the drive, and begin a new game.

The first time you open the help, the patch makes the English help from your Japanese one and
writes it to a new folder `english` in the game folder. Apart from the renamed `KOEIDSND.DLL`, the
game's own files stay as they are.

If the game says "CD Error", it does not find its disc: it checks the drive for the CD music too, so
a copy of the disc without the music tracks is not enough.

If the game is still in Japanese, it is another release. If only the help is in Japanese,
`CDS95EN.PAK` is missing or the game folder is not writable. If Windows reports that `KOEIDSNJ.DLL`
is missing, step 2 was skipped: delete `KOEIDSND.DLL`, install the game again and start over at
step 2.

To uninstall: delete `KOEIDSND.DLL`, `CDS95EN.PAK` and the `english` folder, then rename
`KOEIDSNJ.DLL` back to `KOEIDSND.DLL`.

**Linux (Wine):** the patch needs no DLL override. The game itself wants its disc, with the CD
music, in a CD drive. Get the Japanese game installed first, then add the patch.

## How it works

The patch is two files:

- `KOEIDSND.DLL` takes the place of the game's sound-effect library and passes the sound calls on
  to the original (`KOEIDSNJ.DLL`). When the game starts, it applies the translation in memory:
  English text, font, word wrap, menus and windows. `CDS95.EXE` is not changed on disk.
- `CDS95EN.PAK` holds the changes to the help file as differences against the original. The DLL
  checks the original and writes the English copy to `english\`.

## Building from source

Requirements: Linux, Python 3.10+, clang and lld (LLVM), Wine with its headers and 32-bit import
libraries (`hook/build.sh` looks in `/usr/include/wine` and `/usr/lib/wine/i386-windows`), and the
files of the game disc.

```
python -m venv .venv
.venv/bin/pip install -r requirements.txt
.venv/bin/python tools/setup.py DISC             # unpacks the game files to orig/ and checks them
.venv/bin/python tools/build.py                  # build/KOEIDSND.DLL + build/CDS95EN.PAK
.venv/bin/python tools/install.py GAME_FOLDER    # optional: install for testing (--restore undoes it)
.venv/bin/python tools/package.py 0.9.0          # release/Daikoukai_Jidai_III_PC_English_v0.9.0.zip
```

`tools/setup.py` checks every game file against `tools/files.tsv` (size and SHA-1). `orig/`,
`script/`, `build/` and `release/` are never committed.

## Repository layout

| Path | Contents |
|---|---|
| `tl/events/` | English for the event files (stories, quests, discoveries, rumors), by hash of the original line |
| `tl/exestr.txt`, `exestr_refs.tsv` | English for the program's own strings, by address |
| `tl/rsrc.txt` | Menus and dialogs |
| `tl/hlp.txt`, `hlp_gfx.txt` | The help file and the labels in its pictures |
| `tools/setup.py`, `build.py`, `install.py`, `package.py` | Set up from the disc, build, test-install, package a release |
| `tools/events.py`, `exestr.py`, `rsrc.py`, `patchgen.py` | Event texts; program strings, menus and dialogs -> run-time patches |
| `tools/pixfont.py`, `fontgen.py`, `fit.py` | The English pixel font; checks that descriptions fit |
| `tools/hlp.py`, `hlpgfx.py`, `pak.py` | Help file, its pictures, differences for the release |
| `tools/iso.py`, `isox.py`, `ls11.py` | Disc image and Koei's LS11 / Ls12 archives |
| `hook/` | The DLL: start-up (`main.c`), text and font (`text.c`, `format.c`), program strings (`exepatch.c`), menus and dialogs (`rsrc.c`), name entry (`entry.c`), help (`help.c`), DirectDraw replacement (`minidd.c`) |
| `wine/` | Test setup for Wine: a stand-in for the CD music |

## Credits

- Translation and hacking: [damon-daemon](https://github.com/damon-daemon)
- Daikoukai Jidai III: Costa del Sol © Koei Tecmo. This is an unofficial fan project, not
  affiliated with or endorsed by Koei Tecmo. Please support the official releases.

## License

The tools, fonts, documentation and English translation text in this repository are released under
the [MIT License](LICENSE). This covers only original work in this repository: the game itself and
all of its content (code, Japanese text, graphics, audio) are copyright Koei Tecmo and are not
included or licensed here.
