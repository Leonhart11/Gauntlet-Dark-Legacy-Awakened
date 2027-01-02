# Gauntlet Launcher

A launcher for the native PC versions of the Gauntlet games. Dark Legacy Awakened (this repository's PC port) is the first game;
Legends and Seven Sorrows have slots ready for when native builds exist. It is the same design as Honor Launcher
(the Medal of Honor: Frontline launcher), with its own look.

- Plain C, no .NET or browser. The UI is drawn in software (`src/gfx.c`) and shown in a Win32 window
  (`src/plat_win32.c`). Fonts: Inter and JetBrains Mono (SIL Open Font License, see `fonts/`).
- **No game art ships with it.** Its own look (the rune circle, the tome card, the emblem and the icon) is drawn in code.
  When a game's folder is set, the launcher pulls that game's art from the player's own game files into
  `gldata\art\<game>\` (`src/darklegacy.c`): the title screen (logo and background) and the eight heroes' portraits
  from the character select.
- Pages: Play, Controls, Audio, Graphics, Coop Rules, Game Options, HQ Extras (the game's own settings: game.ini, graphics.ini and
  coop.ini, formats in port/host/settings.h and coop.h), Set up, Save files, Log and Launcher. The sidebar is the selected game's: a planned game has only Play and Launcher. Controls writes `controls.ini` in the game folder
  (format in `CONTROLS.md`): which player uses the keyboard and which controller, and up to three keys or mouse
  buttons per input (including the five attack actions) and two controller buttons. Its "Bind Controls" screen has the
  pictures (`port/host/padart.c`).
- Layout: a page is always 960 units high (`LH`); its width (`LW`, 1400 to 2400) follows the window's shape (`ui_fit`), so take
  positions from `LW` and look at a new page at 1400, 1600 and 1827 (a maximized 16:9 window). Settings are a list of `GSet`
  drawn by `gs_grid`: two columns in a normal window, three in a wide one, fewer with larger text (`gs_cols`). Long help texts
  wrap, buttons side by side become `< value >` where they don't fit, and a page higher than the window scrolls (`sc_begin`, `sc_end`).
- Play starts `GauntletDL.exe` in the game folder, with `-log` while the Log page's switch is on.
- Set up runs `setup\setup.ps1` beside the launcher (the finished game from `program\` and the files of the player's own disc; inside the repository it compiles the game) and reads its
  progress lines: `[ 42%] text | time left`, problems as `error: text`. The page's one game
  folder is both where the setup builds and where Play looks for the game; choosing a folder that already holds a game uses it
  at once. The launcher takes its art from the game again when the folder changes and when a build ends. The setup also puts `SDL2.dll` (SDL2 2.32.10 win32-x64, from
  https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10-win32-x64.zip) beside
  `GauntletDL.exe`: the game reads non-Xbox controllers through it.

- HQ Extras (`src/hdpack.c`): the HQ interface art, a separate download that is never in the repository or a release. The page has
  its switch (`SharpText` in graphics.ini, the game's own HQ Interface line), its folder (`HDAssetsFolder` there; empty: `HQ Assets`
  in the game folder, or `HD Assets` where only that one has the art), a check of the files against the
  SHA-256 list in `hdpack.c` (remembered in `gldata\hdart-check.txt`, so unchanged files are read once) and the download: from MEGA (`mega.h` asks for the address and decrypts), else from the Internet Archive. Changed files only give a warning. The download is
  unpacked in `.download` inside the folder and renamed into place when everything matches. It takes `GauntletDL-Native-HD-Assets-v1.0.zip`,
  or `HQ Assets.zip` with the same art, only on the Archive, when the first isn't there or isn't the
  expected file. The files on MEGA must stay the same as the Archive's, byte for byte. A new version of the art needs a new address, sizes and checksums at the top of `hdpack.c`. `Scenes` in that folder holds the packs of Graphics > Scene
  (`arcade.pak` and `home.pak`), the page's second download: one zip, `GauntletDL-Scenes-v1.0.zip`, checked and installed the same way.
  A download runs beside the game. New files go in at once and the game has them from its next start; files that are replaced wait until
  the game is closed. On Windows the window can be closed too: the launcher then finishes in the background and ends, and starting it again brings it back.
  If that download fails or is cut off, the next start says so once, with a button to continue (`ui_left_draw` in `ui_extras.c`).
  The game runs the same `hdpack.c` for the Download lines in its Graphics menu (`port/host/download.c`, `HD_IN_GAME`); its system part is
  `plat_dl.h`. A lock file in `.download` keeps the two programs apart: the second one shows the first one's progress.
  No release holds them: when one changes, `scene_items`, `scene_tags` and the zip in `hdpack.c` must change with it.
  The scenes' panel also has the settings of the game's Graphics > Scene (`scene_set` in `ui.h`; keys and defaults as in `port/host/settings.c`).
- Save files (`src/saves.c`): the heroes in the game's `save\heroes` folder (the format is at the top of `saves.c`), backups and
  restoring. A backup is a folder in `save\backups` named by its date, with plain copies of the heroes and their control settings.
  A hero deleted there ("Delete...", asks first, refused while the game runs) or in the game (hero pick, Load, X) is moved to such a
  folder too, "... deleted", with the control settings, and can be restored from it.
  "Rename..." (`saves_rename`) gives a hero another name by the game's rules (6 of A to Z, 0 to 9 and _, no name another hero has, no secret
  code), typed in the hero's row. It is refused while the game runs, since that writes the hero back under the old name. The Seals file
  (`.gdlend`) and `online.ini` follow; the steps are those of the game's own rename (`pc_dir_rename`, `trials_hero_rename`): change both.
  "Delete..." on a backup moves its folder to the Recycle Bin (`plat_trash`), and keeps it when that isn't possible; nothing is erased.
  "Back up all" also keeps the settings: controls, graphics, game, coop and online.ini, the original game's options and the launcher's own
  settings without its folders (`launcher.ini` in the backup). An empty file there: there was none, so restoring removes the one there now.
  Backups without settings, from before, restore only heroes. New settings files or launcher settings: add them to the lists in `saves.c`.
  A restore first copies what it replaces to a `... replaced` folder there, puts a hero whose number another hero has by now
  under a free number, and is refused while the game runs. Changes to the save format in the game need the same change here.
  "Import backup..." (`saves_import`) takes a backup, a folder of them, or another copy of the game, checks every file (it may be somebody
  else's: only the known names, with limits; `HDAssetsFolder` and `LobbyUrl` stay this PC's) and copies it to a "... imported" folder there;
  restoring from it is the same as from any other. "Add as new" puts a hero under a free number instead of replacing. A restore that
  fails puts everything back.
  Each hero's row also shows Garm's Seals, achievements and prestige stars from its `.gdlend`. The game has the same backups in Options > Save Files
  (`port/host/savefiles.c` compiles this `saves.c` and `ini.c`): keep both free of anything only the launcher has.
- Music (`src/music.c`): a player at the bottom of the sidebar: song name, back, play/pause, next, mute, volume. A random song starts
  when the launcher opens or a game is picked (off with "Play music" on the Launcher page); every song plays once before one
  comes again. It fades out while the game runs and goes on afterwards. The songs are read from the player's own game files
  (`gdl_songs` in `src/darklegacy.c`: a song is a level's music, named by the game's own level list) and never ship with the
  launcher. Volume, mute and the switch are `[Music]` in gauntlet.ini.
- Updates (`setup\update.ps1`): at its start and from the sidebar button the launcher asks GitHub for the project's releases
  and offers the highest version, never an older one. "Get beta versions" on the Launcher page (`BetaVersions` in gauntlet.ini, given to the
  script as `-Betas 0` or `1`) says whether pre-releases count; until the player chooses, they count only for a copy that is a beta itself. The same answer holds the release
  notes: What's new (`src/ui_updates.c`) shows those of every version since this one as plain text, without the table of
  downloads. Write them in simple Markdown: headings, points, bold. The zip must match GitHub's
  SHA-256; then each top-level file and folder of the release is swapped by renaming, with the old ones in `update\old\`.
  A swap that fails is taken back at once, one that is cut off is taken back at the next start (`update\swap.txt`). The new
  launcher then starts and runs the setup, which puts the new game in the game folder; the old `GauntletDL.exe` stays until
  then. The release's tag must be `v<port/version.txt>` and its zip the name `package.ps1` gives it:
  `GauntletDL-Awakened-v...`. The repository is found by its number, so renaming it on GitHub changes nothing.
- The game can do the same from its title screen (Options, Updates; `port/host/updater.c`): it looks by itself, with the same
  rules and the same two settings, and has the script do the rest: `-Install -Want <version>` while it runs, then `-Finish`,
  which waits for the game to end, runs the setup and starts the new game. `update.lock` keeps two updates apart. The launcher
  tells the game where it is with `-launcher <folder>`.

## Files next to the exe

    GauntletLauncher.exe
    Setup.cmd               the setup without the launcher
    setup\                  setup.ps1, update.ps1, gc_extract.py
    update\                 made by an update: the old version's files, until the next one
    program\                the finished game, its button pictures and version.txt (in a release)
    fonts\*.ttf
    gldata\gauntlet.ini     launcher settings: each game's folder, last game, text size, logs
    gldata\hdart-check.txt  checksums of the HQ art files already read
    gldata\art\<game>\      art taken from your own game files

A game folder holds `GauntletDL.exe` and `game\files\` (the disc's files, with `check.txt`). If the launcher sits in a
game folder, or beside a `GauntletDL-Native` folder, it finds the game by itself.

## Building

- The release zip: `port\tools\package.ps1` (version: `port\version.txt`).
- Windows: `build.cmd [llvm-mingw folder]` (default: `%GDL_LLVM_MINGW%`, then the MOH kit's llvm-mingw) -> `dist\`.
- Linux test: `./build_linux_test.sh <game folder>` renders every page to `test_shots\` (a folder with
  `GauntletDL.exe`, `game\files\check.txt` and `game\files\Gauntlet\TITLE` and `SELECT` is enough).
- The icon: `python src\make_icon.py` writes `src\gauntlet.ico` (needs Pillow).

## Adding a game

Add an entry to `g_games[]` in `src/games.c`: title, theme colours, and two hooks: `find_install` (does a folder hold
the game?) and `extract_art` (write `bg.png`, `logo.png`, `tile.png`, `shot0..7.png` and `shots.ini`), and the exe's
name. Set `playable` to 1. For music in the sidebar add three more: `songs` (list them), `song_seconds` (length) and `song_load`
(one file as 16-bit samples); without them there is no player for that game.
