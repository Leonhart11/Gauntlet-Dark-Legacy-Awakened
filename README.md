# Gauntlet: Dark Legacy Awakened

![Gauntlet: Dark Legacy Awakened, a fan-made PC port](docs/images/01-title.jpg)

**A fan-made PC port.** Gauntlet: Dark Legacy for the GameCube as a real Windows, Linux and Mac program, not an emulator, with
modern controls and co-op for up to 8 players, on one PC or online.

**You need your own disc** (GameCube, USA, Revision 1). No game files are included.

**[Download the latest version](https://github.com/Leonhart11/Gauntlet-Dark-Legacy-Awakened/releases)**

![Eight heroes fighting together in widescreen](docs/images/02-eight-players.jpg)

## Features

- Widescreen and ultra-wide (21:9, 32:9), high resolutions and smooth frame rates, with the game at its original speed
- Keyboard and mouse, or Xbox, PlayStation, Switch and most other controllers, with buttons you can change
- Co-op for up to 8 players, on one PC, online or both
- Host a match, browse open ones or join with a code, with text chat and optional passwords
- Four new hero colors, and an item bar or grid
- Friend's Room: play on a TV in a friend's room, with everybody's hands on their controllers (an optional download)
- A launcher that sets up the game from your disc, backs up your heroes and installs updates when you ask

![The same moment in 4:3 at 640 x 480 and in widescreen at 2560 x 1440](docs/images/03-4x3-and-widescreen.jpg)

![The Sorceress in all eight hero colors](docs/images/05-hero-colors.jpg)

![The online waiting room, with two players on each of two PCs](docs/images/08-online-waiting-room.jpg)

## Installing

You need a graphics card with OpenGL 3.3 and your disc as an `.iso`, `.gcm` or `.ciso` image. Convert `.rvz` and `.gcz` files to
ISO in Dolphin first.

**Windows 10 or 11 (64-bit)**
1. Download the Windows zip and unpack all of it into its own folder.
2. Start `GauntletLauncher.exe`. If Windows warns you, choose More info, then Run anyway.
3. On **Set up**, choose your disc and press **START SETUP**.
4. Press **PLAY**.

**Linux and Steam Deck**
1. Download the Linux file and extract it into its own folder. On a Steam Deck, do this in Desktop Mode.
2. Start `GauntletLauncher`. On **Set up**, press **START SETUP**. It looks for your disc image by itself.
3. Press **PLAY**. For Gaming Mode, right-click `GauntletLauncher` and choose Add to Steam.

**Mac (macOS 11 or newer, Apple Silicon or Intel)**
1. Download the Mac zip, open it and drag the app, **Gauntlet Dark Legacy**, into your Applications folder.
2. Open the app. The Mac says it can't check it, because this free project has no paid Apple signature. Press **Done**, not Move to
   Trash.
3. Open **System Settings > Privacy & Security**, scroll down to the message about Gauntlet Dark Legacy and press **Open Anyway**. The
   Mac asks once more, and for your password. You only do this the first time. On macOS 14 or older you can instead hold Control,
   click the app and choose Open.
4. On **Set up**, press **Browse...**, choose your disc and press **START SETUP**. If the Mac asks whether the app may use the folder
   your disc image is in, allow it. Copying takes a minute or so.
5. Press **PLAY** on the **Play** page.

Your heroes and settings are in your Library, under `Application Support/Gauntlet Dark Legacy/GauntletDL-Native`, unless you chose
another folder. **Open folder** on the **Play** page shows them. To update later, replace the app with the new one, open it and press
**UPDATE GAME** on **Set up**. Your heroes and settings stay.

Share the download, never the game folder it makes: that one contains data from your disc.

## Optional extras

The game is complete without these. Both are on the Internet Archive.

- **[HQ interface art](https://archive.org/details/gauntlet-dl-native-hd-assets-v-1.0)** (83 MB): sharper menus, letters, maps and
  loading pictures. Press **Download** on the launcher's **HQ Extras** page, or choose it in the game under
  **Graphics > Picture > HQ Interface**, also while you play. Or download and
  unzip `HQ Assets.zip`, press **Open folder** on the **Play** page and put the whole `HQ Assets` folder in there, beside
  `GauntletDL.exe`.
- **[Arcade and Friend's Room](https://archive.org/details/gauntlet-dl-arcade-add-on-3)** (114 MB): play on a cabinet in an arcade, or
  on a TV in a friend's room. Choose **Download** in the game under **Graphics > Scene**, or press it under
  **Scenes** on the launcher's **HQ Extras** page, then pick the scene in the game. Only tried on Windows so far.

![The hero select screen with the original art and with the HQ Interface](docs/images/09-hq-interface.jpg)

![Friend's Room: the game on a TV, with eight pairs of hands on their controllers](docs/images/11-friends-room.jpg)

## Online play and privacy

Matches run directly between the players' PCs, so players in a match can see each other's internet address. While a match is open, the
match list also holds its name, the host's internet and home network address, and a rough location guessed from the internet address
(to estimate the ping). Somebody who joins leaves their internet address there for about a minute, so that the two PCs find each other.
The list never shows addresses, but the host's goes to everyone who joins. All of it is deleted when the match ends; what stays is how many
joins worked, per day and game version.

## Building it yourself

See [port/README.md](port/README.md) for the game and [launcher/README.md](launcher/README.md) for the launcher.

## Credits and license

- Built on the decompilation by [TechLovin](https://github.com/TechLovin/gauntlet-dark-legacy-gune5d).
- **The PC port is under the [MIT license](LICENSE-MIT):** you may use, change and share it, also in your own
  project, but you must keep the copyright notice, "Copyright (c) 2026 Leonhart11", and the license text with it. This covers Leonhart11's
  own work: `port/`, `launcher/`, `.github/` and the changes made for the PC version in `src/` and `include/`.
- The decompilation, which is everything else in this repository, is TechLovin's work and stays under [CC0 1.0](LICENSE).
- The fonts (`launcher/fonts/`), the stb libraries (`launcher/third_party/`, `port/unix/third_party/`), zlib (`src/zlib/`) and the
  button letters have their own licenses: see [THIRD-PARTY.txt](port/release/THIRD-PARTY.txt).
- The hands in the Friend's Room are based on ["hand" by kevinruiz](https://sketchfab.com/3d-models/hand-a43c9c9059b24e2aa4af08d1a76f0916)
  ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)), posed, reshaped and recolored.
- Gauntlet: Dark Legacy belongs to its owners, and none of these licenses covers it. This is an unofficial fan project, not affiliated with them.
