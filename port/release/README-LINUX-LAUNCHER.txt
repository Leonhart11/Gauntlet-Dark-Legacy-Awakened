Gauntlet: Dark Legacy Awakened, a fan-made port: Linux version with the launcher
================================================================================

A real Linux program: no Wine, no Proton, no emulator. No game files are included.

You need your own Gauntlet: Dark Legacy disc for GameCube, USA, Revision 1 (GUNE5D), as an .iso, .gcm or .ciso image.
Convert .rvz and .gcz files to ISO in Dolphin first. Other versions of the disc are refused. About 1.5 GB of free space.


INSTALLING
1. Extract the whole archive into a folder of its own that can stay, for example in your home folder.
2. Start GauntletLauncher. If it is opened as text instead: right-click it, Properties, Permissions, and allow running it.
3. On the Set up page press START SETUP. The disc image is found by itself in Downloads, Desktop, Documents, beside this
   folder, on SD cards and USB drives and in EmuDeck's folders; Browse chooses another one. It takes a minute or so.
4. Press PLAY on the Play page.

It runs on 64-bit Intel or AMD PCs with OpenGL 3.3 and SDL2 (package libsdl2-2.0-0, SDL2 or sdl2-compat). Updates need
Python 3, downloads libcurl, and choosing a file kdialog or zenity. Most systems have all of them.


STEAM DECK
1. Hold the power button, choose Switch to Desktop, and extract the archive there.
2. Right-click GauntletLauncher and choose Add to Steam. If that isn't in the menu: in Steam choose Games, Add a Non-Steam
   Game, Browse, and pick it.
3. Go back to Gaming Mode. The launcher is in your library under Non-Steam.
4. Choose the controller layout "Gamepad" for it (controller symbol on its page in the library).
In the launcher the left stick moves the pointer, A clicks, the right stick scrolls, and L1 and R1 change the page. The touch
screen and the right trackpad work too. In the game all of the Deck's controls are one player; another controller joins with
its Start button.

Have the version without the launcher already? On the Set up page press Change... and choose its folder. Your heroes, settings
and game files are used as they are.


SAVES AND SETTINGS
They are in the game folder, GauntletDL-Native inside this one unless you chose another ("save" and the .ini files). Running
the setup again keeps them, and so does an update. The Save files page makes backups and brings deleted heroes back.
For a newer version press the update button, or copy a new release's files over this folder; then run the setup once more.
Never share the game folder: "game" in it holds the files of your disc.
If something goes wrong, send gdl.log, gdl_game.log and gdl_error.txt from the game folder.
After another start of the game the first two are called gdl_previous.log and gdl_previous_game.log.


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
- Inter and JetBrains Mono (fonts): SIL Open Font License 1.1, the texts are in "fonts".
- stb_image, stb_image_write and stb_truetype by Sean Barrett and contributors: public domain, or the MIT license.
- LLVM and GNU C++ runtime parts: Apache 2.0 with LLVM exceptions; GPL 3 with the GCC Runtime Library Exception.
- The hands in the Friend's Room (home.pak, a separate download) are based on "hand" by kevinruiz,
  https://sketchfab.com/3d-models/hand-a43c9c9059b24e2aa4af08d1a76f0916, CC BY 4.0,
  https://creativecommons.org/licenses/by/4.0/. Changed: posed, reshaped, recolored, with fur, claws and hooves.
- zlib 1.0.4, the parts the game uses, reconstructed and changed from the original. Copyright (C) 1995-1996 Jean-loup
  Gailly and Mark Adler. This software is provided 'as-is', without any express or implied warranty. In no event will the
  authors be held liable for any damages arising from the use of this software.
- SDL2 (zlib license) and libcurl (curl license) are used from your system and are not in this archive.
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
