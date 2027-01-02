Gauntlet: Dark Legacy Awakened, a fan-made port: Mac version with the launcher
==============================================================================

A real Mac program for Apple Silicon and Intel: no Wine, no emulator. No game files are included. macOS 11 or newer.

You need your own Gauntlet: Dark Legacy disc for GameCube, USA, Revision 1 (GUNE5D), as an .iso, .gcm or .ciso image.
Convert .rvz and .gcz files to ISO in Dolphin first. Other versions of the disc are refused. About 1.5 GB of free space.


INSTALLING
1. Open the zip, and drag the app, "Gauntlet Dark Legacy", into your Applications folder.
2. Open it. The Mac says that it can't check the app, because this free fan project has no paid Apple signature. Press Done
   (not Move to Trash).
3. Open System Settings, Privacy & Security, scroll down to the message about Gauntlet Dark Legacy and press Open Anyway. The
   Mac asks once more, and for your password. This is only needed the first time.
   On macOS 14 or older you can instead hold Control, click the app, and choose Open.
4. On the Set up page press Browse, choose your disc image, and press START SETUP. The Mac may ask if the app can use the
   folder the image is in: allow it. Copying takes a minute or so.
5. Press PLAY on the Play page.

Only allow an app like this when you got it from the project's own GitHub page.


SAVES AND SETTINGS
They are in your Library, in Application Support/Gauntlet Dark Legacy/GauntletDL-Native ("save" and the .ini files), unless
you chose another folder. Open folder on the Play page shows it. The Save files page makes backups and brings deleted heroes
back.
For a newer version replace the app with the new one, open it, and run the setup once more; saves and settings are kept. The
game's title screen says when there is one, but on a Mac it can't install it by itself yet.
Never share the game folder: "game" in it holds the files of your disc.
If something goes wrong, send gdl.log, gdl_game.log and gdl_error.txt from the game folder.
To remove everything, delete the app and the folder Gauntlet Dark Legacy in Application Support. Your heroes are in there.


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
- Inter and JetBrains Mono (fonts): SIL Open Font License 1.1, the texts are in the app, Contents/Resources/fonts.
- stb_image, stb_image_write and stb_truetype by Sean Barrett and contributors: public domain, or the MIT license.
- SDL2 2.32.10 (libsdl.org), zlib license. Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>
- The hands in the Friend's Room (home.pak, a separate download) are based on "hand" by kevinruiz,
  https://sketchfab.com/3d-models/hand-a43c9c9059b24e2aa4af08d1a76f0916, CC BY 4.0,
  https://creativecommons.org/licenses/by/4.0/. Changed: posed, reshaped, recolored, with fur, claws and hooves.
- zlib 1.0.4, the parts the game uses, reconstructed and changed from the original. Copyright (C) 1995-1996 Jean-loup
  Gailly and Mark Adler.
- For SDL2 and zlib: This software is provided 'as-is', without any express or implied warranty. In no event will the authors
  be held liable for any damages arising from the use of this software. Permission is granted to anyone to use this software
  for any purpose, including commercial applications, and to alter it and redistribute it freely, subject to the following
  restrictions: 1. The origin of this software must not be misrepresented; you must not claim that you wrote the original
  software. If you use this software in a product, an acknowledgment in the product documentation would be appreciated but is
  not required. 2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original
  software. 3. This notice may not be removed or altered from any source distribution.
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
