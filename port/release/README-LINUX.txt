Gauntlet: Dark Legacy Awakened, a fan-made port: Linux version without the launcher
===================================================================================

A real Linux program: no Wine, no Proton, no emulator. No game files are included.

You need your own Gauntlet: Dark Legacy disc for GameCube, USA, Revision 1 (GUNE5D), as an .iso, .gcm or .ciso image.
Convert .rvz and .gcz files to ISO in Dolphin first. Other versions of the disc are refused. About 1.5 GB of free space.


STEAM DECK
1. Hold the power button and choose Switch to Desktop.
2. Copy this archive and your disc image to the Deck, for example with a USB drive, into Downloads.
3. Right-click the archive and choose Extract. Put the folder where it can stay, for example in your home folder.
4. In the folder, right-click gauntlet_dl and choose Add to Steam. If that isn't in the menu: in Steam choose
   Games, Add a Non-Steam Game, Browse, and pick gauntlet_dl.
5. Go back to Gaming Mode. The game is in your library under Non-Steam. It can also be started on the desktop: if a line
   there says that Steam's desktop controls are on, hold the Menu button until they change to game controls.
6. Choose the controller layout "Gamepad" for the game (controller symbol on its page in the library). Sticks, buttons,
   trackpads and touch screen are always one player, whatever the layout. Another controller joins with its Start button.

The first start finds the disc image and copies the game's files out of it into the folder "game", which takes a
minute or so. After that the image isn't needed any more. It is looked for beside the program and one folder above
it, in Downloads, Desktop, Documents and the folders in them, in your home folder, on SD cards and USB drives, and in
EmuDeck's folders.


OTHER LINUX PCS
A 64-bit Intel or AMD PC with OpenGL 3.3 and SDL2 (package libsdl2-2.0-0, SDL2 or sdl2-compat). Start ./gauntlet_dl


GOOD TO KNOW
- Heroes and settings are in this folder ("save" and the .ini files).
- For a newer version choose Options, Updates on the title screen: it shows what is new and installs it when you say so (this
  needs Python 3). Or extract the new version, copy its files into this folder and replace the old ones. Either way heroes,
  settings and the "game" folder stay, and Steam still finds the game.
- Options in the game holds all settings. Bar, Grid, controls and online play are the same as in the Windows version, and
  you can play online with Windows players who have the same version.
- If something goes wrong, send gdl.log, gdl_game.log and gdl_error.txt.
- Never share this folder once the game was set up: "game" holds the files of your disc.


DELETING A HERO, AND BRINGING ONE BACK
In the hero pick choose Load, put the cursor on the hero and press X (on a keyboard the key shown). The game asks first, and No
is the first choice. The hero isn't erased: its files move to a folder in "save/backups" named after the date and time, with
"deleted" at the end. To bring the hero back:
1. Close the game. On a Steam Deck switch to Desktop Mode, and open the game's folder.
2. Open save/backups and the newest folder that ends in "deleted". It holds hero_0000.gdlhero, or another number, and often
   hero_0000.gdlctl and hero_0000.gdlbinds (the hero's own control settings)
   and hero_0000.gdlend (what the hero earned in the random portal).
3. Move the files into save/heroes.
4. If a file with that name is there already, it's another hero: don't replace it. Give your files a number that isn't used
   yet first, the same for all, for example hero_0007.gdlhero and hero_0007.gdlctl.
5. Start the game. The hero is in the Load list again.


ONLINE PLAY AND PRIVACY
Matches run directly between the players' PCs, so players in a match can see each other's internet address. While a match is open,
the match list on the internet holds its name, the host's internet and home network address, and a rough location guessed from the
internet address (to estimate the ping). Somebody who joins leaves their internet address there for about a minute. All of it is
deleted when the match ends. What stays is how many joins worked, per day and game version.


CREDITS AND LICENSE
Built on TechLovin's decompilation: https://github.com/TechLovin/gauntlet-dark-legacy-gune5d
The PC port is Copyright (c) 2026 Leonhart11, under the MIT license (LICENSE-MIT.txt): you may use, change and share it if you
keep that notice and the license text with it. TechLovin's decompilation stays under CC0 1.0
(LICENSE.txt). Other people's parts are listed below.
None of this covers Gauntlet: Dark Legacy itself, which belongs to its owners. This is an unofficial fan project, not
affiliated with or endorsed by Warner Bros. Games, Midway or Nintendo.


THIRD-PARTY PARTS
- Inter (Inter-Bold.ttf): SIL Open Font License 1.1, see Inter-LICENSE.txt.
- stb_image and stb_truetype by Sean Barrett and contributors: public domain.
- LLVM and GNU C++ runtime parts: Apache 2.0 with LLVM exceptions; GPL 3 with the GCC Runtime Library Exception.
- The hands in the Friend's Room (home.pak, a separate download) are based on "hand" by kevinruiz,
  https://sketchfab.com/3d-models/hand-a43c9c9059b24e2aa4af08d1a76f0916, CC BY 4.0,
  https://creativecommons.org/licenses/by/4.0/. Changed: posed, reshaped, recolored, with fur, claws and hooves.
- zlib 1.0.4, the parts the game uses, reconstructed and changed from the original. Copyright (C) 1995-1996 Jean-loup
  Gailly and Mark Adler. This software is provided 'as-is', without any express or implied warranty. In no event will the
  authors be held liable for any damages arising from the use of this software.
- SDL2 (zlib license) is used from your system and is not in this archive.
- The letters on the drawn buttons (on every screen) are outlines of DejaVu Sans Bold. Its changes are in the
  public domain; the font it comes from:

    Copyright (c) 2003 by Bitstream, Inc. All Rights Reserved. Bitstream Vera is
    a trademark of Bitstream, Inc.

    Permission is hereby granted, free of charge, to any person obtaining a copy
    of the fonts accompanying this license ("Fonts") and associated
    documentation files (the "Font Software"), to reproduce and distribute the
    Font Software, including without limitation the rights to use, copy, merge,
    publish, distribute, and/or sell copies of the Font Software, and to permit
    persons to whom the Font Software is furnished to do so, subject to the
    following conditions:

    The above copyright and trademark notices and this permission notice shall
    be included in all copies of one or more of the Font Software typefaces.

    The Font Software may be modified, altered, or added to, and in particular
    the designs of glyphs or characters in the Fonts may be modified and
    additional glyphs or characters may be added to the Fonts, only if the fonts
    are renamed to names not containing either the words "Bitstream" or the word
    "Vera".

    This License becomes null and void to the extent applicable to Fonts or Font
    Software that has been modified and is distributed under the "Bitstream
    Vera" names.

    The Font Software may be sold as part of a larger software package but no
    copy of one or more of the Font Software typefaces may be sold by itself.

    THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
    OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF MERCHANTABILITY,
    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF COPYRIGHT, PATENT,
    TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL BITSTREAM OR THE GNOME
    FOUNDATION BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, INCLUDING
    ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL DAMAGES,
    WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF
    THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM OTHER DEALINGS IN THE
    FONT SOFTWARE.

    Except as contained in this notice, the names of Gnome, the Gnome
    Foundation, and Bitstream Inc., shall not be used in advertising or
    otherwise to promote the sale, use or other dealings in this Font Software
    without prior written authorization from the Gnome Foundation or Bitstream
    Inc., respectively. For further information, contact: fonts at gnome dot
    org.
