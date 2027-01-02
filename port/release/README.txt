Gauntlet: Dark Legacy Awakened
==============================

A fan-made PC port: the GameCube game as a Windows program. It is not an emulator. No game files are included: they come from
your own disc.

Project page, source code and new versions:
https://github.com/Leonhart11/Gauntlet-Dark-Legacy-Awakened


WHAT YOU NEED
- Windows 10 or 11, 64-bit, and a graphics card with OpenGL 3.3
- Gauntlet: Dark Legacy for GameCube, USA, Revision 1 (GUNE5D), as an .iso, .gcm or .ciso image, or extracted with
  Dolphin. Convert .rvz and .gcz files to ISO in Dolphin first. Other versions of the disc are refused.
- About 1.5 GB of free space, and an internet connection for the first setup. It downloads Python and SDL2 (about 12 MB) from
  their official sites and checks each download.


INSTALLING
1. Unpack the whole zip into a folder of its own, one you can write to (not Program Files).
2. Start GauntletLauncher.exe. Windows may warn about it because it is not signed: More info, then Run anyway.
3. On the Set up page choose your disc and press START SETUP. It takes a minute or so.
4. Press PLAY on the Play page.

Without the launcher: drop your disc image on Setup.cmd, then start GauntletDL-Native\GauntletDL.exe.

Share the release zip, never the GauntletDL-Native folder: it contains your disc's files.


PLAYING
These are the default controls. Change them in the game (Options, Controls, Bind Controls) or on the launcher's Controls page.
Audio, graphics, co-op rules and game options are in the game's Options menu and in the launcher too. What you change in
the launcher applies the next time the game starts.

                     Keyboard and mouse                  Controller (Xbox names)
  Move               W A S D                             Left stick
  Aim                Mouse pointer (Cursor Aim)          Right stick
  Attack / accept    J, Space, left mouse button         A
  Heavy attack       I, right mouse button               Y
  Magic              L, middle mouse button              X
  Turbo / block      E, mouse back button                B
  Charge             Q, mouse forward button             LT
  Strafe             Shift                               RT
  Team combo         C                                   RB or Back
  Items              R use, F close, 1 and 2 or the      D-pad
                     mouse wheel choose
  Pause / join       Enter or Esc                        Start
  Aim mode           T (at the pointer, or where you move)
  Online chat        Tab (Enter sends, Esc closes)
  Fullscreen         F11 or Alt+Enter

Controllers have a second layout, Thumbs on Sticks (Controls > Bind Controls): RB attack, RT heavy attack, LB turbo / block,
LT strafe, left stick click charge, right stick click or Back team combo. A, B, X and Y stay as above.

The right stick turns the hero while the left one moves them, and attacks go that way. It does not attack by itself. Let go of it
and attacks go where the hero walks, as before.

The mouse works in the menus too. The pointer is a gauntlet in your hero's color; choose its finish in Controls.

Co-op: up to 8 players. Press Start on a free controller or keyboard to join, also in the middle of a level.
Special items: Controls > Special Items sets how you pick them, one choice for keyboard and mouse and one for controllers, for each
player. Bar turns a row of twelve slots above your panel. Grid shows the same slots: the D-pad opens it, A uses, B closes. Both
hide after a few seconds. On the same page, Bar Slots or Grid Slots sets which item goes in which
slot, and keeps slots for items you do not have yet.
Exits: when a hero waits at a level's exit, the others see a prompt and can press Close Items (F, or D-pad down) to teleport
beside it. You still step onto the exit yourself. It is off in boss fights and bonus levels.
Hero colors: on the hero pick screen, up and down change the color. There are eight, with any number of players,
each original color followed by its new one: yellow, white, blue, purple, red, orange, green, teal.
Friend's Room: Scene in the game's Graphics options shows the game on a TV in a friend's room, with everybody's hands on their controllers.
Arcade shows it on a cabinet in an arcade. Both are one separate download: choose Download on the Scene line,
or press Download under Scenes on the launcher's HQ Extras page. The HQ Interface line in Graphics, Picture has a Download too while its
files are missing. You can keep playing meanwhile. The files go in HQ Assets\Scenes in the GauntletDL-Native folder.
Online: up to 8 players. Everybody in a match should have the same version.
A level starts once everyone has loaded it. The game waits up to a minute for a slow PC, which then comes in later.
Online chat: while it is open, drag it to another place with the left mouse button or pull its lower right corner to
resize it. The game remembers both.
Matches run directly between the players' PCs, so players in a match can see each other's internet address.
While you host, the game asks your router to open one port (UDP 26777) for it, so that more players get through, and closes it
when the match ends. Not every router does that. OpenPort=0 under [Online] in online.ini switches it off.
While a match is open, the match list on the internet holds its name, the host's internet and home network address, and a rough
location guessed from the internet address (to estimate the ping). Somebody who joins leaves their internet address there for about
a minute, so that the two PCs find each other. The list never shows addresses, but the host's goes to everyone who joins. All of it
is deleted when the match ends. What stays is how many joins connected and how many got no answer, per day and game version.


SAVES AND SETTINGS
They are in the GauntletDL-Native folder (save\ and the .ini files). Running the setup again keeps them.
"Back up all" on the launcher's Save files page copies your heroes and settings to save\backups in that same folder. Before you
delete the folder, copy save\ and the .ini files somewhere else; copy them into the new GauntletDL-Native folder to get them back.
To bring in a backup from another folder or PC, press "Import backup..." there and choose its folder.
It then appears in the list, where you choose what to bring back. What that replaces is kept as a backup too.
To delete a hero, press "Delete..." on the launcher's Save files page, or choose Load where heroes are picked in the game and
press X (the button shown beside "Delete") on their name. Both ask first. A deleted hero goes to a folder of its own in save\backups; the launcher's Save files page can bring it back.
To rename a hero, press "Rename..." on the launcher's Save files page while the game is closed, or choose Load where heroes are
picked in the game and press Y (the button shown beside "Rename") on their name. Everything else about the hero stays. A hero
somebody is playing can't be renamed.
"Delete..." beside a backup there moves that backup to the Recycle Bin.
The launcher plays the game's music from your own game files, one random song after another, and is quiet while the game
runs. The player is at the bottom left; "Play music" on the Launcher page turns it off for good.

The launcher looks for a new version on GitHub when it starts (you can turn that off on its Launcher page). Press the
"Get ..." button at the bottom left to install it: the launcher replaces its own files, restarts and puts the new game in place.
The game does the same on its title screen: Options, Updates shows what is new and installs it when you say so.
Your saves, settings and the files from your disc are kept, and you don't need the disc image again.


KNOWN ISSUES
- There are still bugs. Back up the save folder now and then.
- Online play has had little testing between different homes, and some connections can't get through yet.
- The menus use the game's original pictures, which look soft on large screens. Sharper ones are an optional download; see
  the project page.

Reporting a bug: include gdl.log, gdl_game.log and gdl_error.txt from the GauntletDL-Native folder. If you have started the
game again since, the first two are called gdl_previous.log and gdl_previous_game.log. If the setup failed, include
setup.log. The logs can contain folder names from your PC and the names of players, so look through them before you post
them. No passwords, chat texts or internet addresses are in them. The launcher's Log page turns the logs off.

Crash reports are off unless you switch them on (launcher, Log page, or Game Options in the game). Then the game shows a
short report after a crash and asks before it sends it. No names, chat, addresses, match codes, folders or saves are in it,
and it is deleted within 30 days.


CREDITS AND LICENSE
Built on TechLovin's decompilation: https://github.com/TechLovin/gauntlet-dark-legacy-gune5d
The PC port is Copyright (c) 2026 Leonhart11, under the MIT license (LICENSE-MIT.txt): you may use, change and share it if you
keep that notice and the license text with it. TechLovin's decompilation stays under CC0 1.0
(LICENSE.txt). Other people's parts are listed in THIRD-PARTY.txt.
None of this covers Gauntlet: Dark Legacy itself, which belongs to its owners. This is an unofficial fan project, not
affiliated with or endorsed by Warner Bros. Games, Midway or Nintendo.
