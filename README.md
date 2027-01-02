<div align="center">

<img src="assets/banner.png" alt="Home Screen Manager">

---

🇩🇪 [Deutsch](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_DE.md) · 🇬🇧 **English** · 🇪🇸 [Español](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_ES.md) ·  🇫🇷 [Français](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_FR.md) · 🇮🇹 [Italiano](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_IT.md) · 🇧🇷 [Português](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_PT.md) · 🇹🇷 [Türkçe](https://github.com/lazyboy6791/PS5HomeScreenManager/blob/main/readme/README_TR.md)

---

**It only does everything on your PS5 home screen.**<br>
Create Folders; Custom Fonts, Themes, Music, Avatars, Tile Icons,<br>Still & Live Wallpapers; Rearrange, Rename & Hide any Tile and much more...

![Platform Playstation 5](https://img.shields.io/badge/Platform-PlayStation%205-003791?style=flat&amp;logo=playstation)
![Tested on FW 13.60](https://img.shields.io/badge/tested-FW%2013.60-2ea44f)
![Version 2.6](https://img.shields.io/badge/version-2.6-7a4bf2)
![License GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-555)

</div>

---

<div align="center">
<details>
<summary><b>📸 Click to expand for some Screenshots 📸</b></summary>
<br>
<div align="left">
<b>Folder Layout "Grid 2x2"</b>
<img src="assets/screenshot004.png" alt="Folder Layout Grid 2x2">
<br>
<b>Folder Layout "Grid 3x3"</b>
<img src="assets/screenshot005.png" alt="Folder Layout Grid 3x3">
<br>
<b>Folder Layout "Feature"</b>
<img src="assets/screenshot002.png" alt="Folder Layout Feature">
<br>
<b>Folder Layout "Stack"</b>
<img src="assets/screenshot003.png" alt="Folder Layout Stack">
<br>
<b>Icon View in Opened Folder</b>
<img src="assets/screenshot006.png" alt="Icon View in Opened Folder">
<br>
<b>Compact View in Opened Folder</b>
<img src="assets/screenshot007.png" alt="Compact View in Opened Folder">
<br>
<b>List View in Opened Folder</b>
<img src="assets/screenshot008.png" alt="List View in Opened Folder">
<br>
<b>Redirect the PS Store, PS+ & Welcome Hub Tiles to Anywhere you like</b>
<img src="assets/screenshot001.png" alt="Redirect PS Store, PS+ & Welcome Hub to anywhere you like">
<br>
</details>
</div>
</div>

---

> [!IMPORTANT]
> Your changes to the home screen stay in place even when the PS5 isn't jailbroken. Home Screen Manager writes them into the console's own database, so they survive restarts and boots. Some features, like opening folders, will not work unless Home Screen Manager is loaded either through autoload, a payload manager or the tile in the media tab after the jailbreak. Read the [Installation Guide](https://github.com/lazyboy6791/PS5HomeScreenManager#installation-guide) for more details. For the best experience access the HSM menu from a PC or phone in the same network as the PS5 under `http://<PS5-IP>:9797`.

## Home Screen Manager Features

**NOTHING IS EVER DELETED! A SAFETY BACKUP IS MADE OF EVERYTHING! EVERY CHANGE CAN BE UNDONE!**

   - **[Installation Guide](https://github.com/lazyboy6791/PS5HomeScreenManager#requirements)**
   - **[Create Your Own Folders](https://github.com/lazyboy6791/PS5HomeScreenManager#folders)**
   - **Rename any Tile**
   - **Hide any Tile**
   - **[Rearrange Tiles and Folders](https://github.com/lazyboy6791/PS5HomeScreenManager#rearrange-tiles-and-folders)**
   - **Move Tiles Between Tabs**
   - **Custom Icons on any Tile or Folder**
   - **Start any Game/App from the Menu through PC or Phone**
   - **[Custom PS Store, PS+ and Welcome Hub Tiles](https://github.com/lazyboy6791/PS5HomeScreenManager#ps-store-ps-and-welcome-hub-tiles)**
   - **[Custom Wallpapers on any Tile or Folder](https://github.com/lazyboy6791/PS5HomeScreenManager#wallpapers)**
   - **[Animated Backgrounds](https://github.com/lazyboy6791/PS5HomeScreenManager#animated-backgrounds)**
   - **[Custom Profile Picture (Avatar)](https://github.com/lazyboy6791/PS5HomeScreenManager#profile-pictures)**
   - **[Custom Home Screen Music](https://github.com/lazyboy6791/PS5HomeScreenManager#home-screen-music)**
   - **[Custom System Font](https://github.com/lazyboy6791/PS5HomeScreenManager#system-font)**
   - **[Clean Up Game Names](https://github.com/lazyboy6791/PS5HomeScreenManager#clean-up-game-names)**
   - **[Quiet Autoload](https://github.com/lazyboy6791/PS5HomeScreenManager#start-up-options)**
   - **[Export & Import All of Your Customizations](https://github.com/lazyboy6791/PS5HomeScreenManager#export--import)**
   - **[Playstaton 5 App](https://github.com/lazyboy6791/PS5HomeScreenManager#playstation-5-app)**
   - **Light and Dark Mode**


## Requirements

- A jailbroken PS5 (tested on firmware **13.60**)
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) and/or [ShadowMount+](https://github.com/drakmor/ShadowMountPlus)
- `HomeScreenManager.elf` and/or **PPSA979797.zip** from the [Releases](../../releases) page, [Prospero Store](https://prosperostore.net/app/PPSA97979/), [Brewology](https://store.brewology.com/ps5/home-screen-manager/) or [Recomp Store](https://recompstore.com/game/SUB8268)


## Installation Guide

There are 2 methods to install home screen manager. For best results use both but you will also have to update them independently.

**Method 1:** Start [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) on the PlayStation 5 and add the latest `HomeScreenManager.elf` from the [Releases](../../releases) page in any one of the following ways:
   - **In Payload Manager:** Go to **Settings > Multiple Payload Sources > Manage Sources**, add [this URL](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/payloads.json) and download it from there. Updates will also be picked up if you choose this method.
   - **Phone or PC:** In the same network as the PS5 open `http://<PS5-IP>:8084`, go to **Get Payloads > Upload ELF Payload**, and choose the file on your device.
   - **USB drive:** Copy the file to the root of an exFAT or FAT32 drive, in payload manager go to **Settings > Scan USB Payloads**, then go to **Get Payloads > USB Storage > Copy to Internal**.
   - **FTP or File Manager:** Copy the file from your device to `/data/pldmgr/payloads/`.
   - Launch **HomeScreenManager** from the Payload Manager.
   - The menu opens in the PS5 browser and is also accessible on a PC or phone in the same network as the PS5 under `http://<PS5-IP>:9797`.
>  [!Note]
> Add HSM to payload managers autoloader so its features are always available.
> - In Payload Manager, go to **Autoload > Add Item to Sequence** and choose **HomeScreenManager**.
> - In Home Screen Manager, open the **Start-Up Options** and choose **Quiet when started by Autoload**.
> - From then on HSM will start silently in the background. The menu will still be accessible through a PC or phone in the same network as the PS5 under `http://<PS5-IP>:9797` and the menu in the PS5 browser is also still accessible by re-launching HSM again through payload manager or the **tile in the media tab** as described in **Method 2**. 

**Method 2:** Install a tile in the Media Tab on the PS5
   - Download the latest **PPSA97979.zip** from the [Releases](../../releases) page, [Prospero Store](https://prosperostore.net/app/PPSA97979/), [Brewology](https://store.brewology.com/ps5/home-screen-manager/) or [Recomp Store](https://recompstore.com/game/SUB8268)
   - Copy the unzipped **PPSA97979 Folder** to `/data/homebrew/` on your PS5 via **FTP or File Manager**.
   - Once it finishes [ShadowMount+](https://github.com/drakmor/ShadowMountPlus) will pick it up and **install a tile in the media tab**
   - Click on the tile and home screen manager will be loaded
   - The menu opens in the PS5 browser and is also accessible on a PC or phone in the same network as the PS5 under `http://<PS5-IP>:9797`.
>  [!IMPORTANT]
> When using only method 2 you will always have to start HSM manually after the jailbreak to use its features.

## Getting Started

| To... | Do this |
|---|---|
| Hide a tile | Find it with the search box or the tab filters, then press **Hide**. **Show** brings it back. |
| Make a folder | Press **Create a New Folder**, give it a name, choose a tab and colour, tap the games, and press **Save folder**. |
| Rename a tile, or change its picture or background | Press **Edit** next to it. |
| Start a game or app | Press **Open**. It works for hidden ones too. |
| See your changes | Hiding and folders show after you open and close any game, or restart. Names, pictures and backgrounds show after **Refresh home screen now**. |

## The Menu

1. **Folders and Tiles**
2. **Folder and Tile Options**
3. **PS Store, PS+ and Welcome Hub Tiles**
4. **Wallpapers**
5. **Animated Backgrounds**
6. **Profile Pictures**
7. **Home Screen Music**
8. **System Font**
9. **Clean Up Game Names**
10. **Start-Up Options**
11. **Update Settings**
12. **Export & Import**
13. **Advanced Settings**

The **Language** list at the top, under the Light mode button, shows the menu, the folder pages and the notifications on the console in English, German, French, Spanish, Portuguese, Italian or Turkish. **Same as the console** (the default) follows the language the PS5 is set to; a language without a list shows English. The log stays in English.

## Folders

A folder is one tile on the **Games** or **Media** tab. Selecting it opens a page that looks like the Game Library: pick a game and it starts.

- Games in a folder are hidden from the home screen. A game can be in more than one folder, and it stays hidden while it is in any of them. Take it out of its last folder and it comes back, unless you had hidden it before.
- Give the folder a colour (**PS5 style** is a still blend of the colours of the PS5's own highlight ring), or choose the chequered swatch for **no colour** (see-through).
- Use the games as the folder picture (five styles: Grid 2×2, Grid 3×3, Stack, Feature, Single), or choose your own picture and background. Every picture you choose opens a crop and zoom window first.
- **Show random games on the folder cover**, **Random colour** and **Random layout** (in the folder editor, for the automatic picture; each can be ticked on its own) change the cover now and then: other games of the folder, another of the twelve plain colours, another layout (Grid 2×2, Grid 3×3, Stack or Feature; not Single). They change when the folder is opened and when a game starts, at most as often as **Change every** allows (**Default**: every time, or 5 to 120 minutes). Every game and every colour is shown before any comes again, and the colour and layout you chose stay saved for when you untick them. The new cover shows when the home screen redraws, for example when you come back from a game. With your own picture all three are unticked and greyed out. A game that is no longer installed is taken off the cover by itself (when Home Screen Manager starts and when the folder is opened), random or not.
- Web apps such as Payload Manager can go in folders too. Selecting one opens its page.
- If another game is running, the folder page asks before closing it.
- The d-pad works on the folder page. The first game is highlighted when a folder opens, the d-pad moves the highlight, and X starts the highlighted game. Moving the pointer takes over again.
- The folder page shows the folder's picture and name at the top, a row with the count, the **Sort by** button and the **View** menu (**Icon** with the pictures, **Compact** with the picture and title in a row, or **List** with the titles only) and a menu next to it for **Tiles per row** (Icon, 5 to 10, default 6) or **Columns** (Compact and List, 1 to 3, default 1); your choices are remembered, and an **Edit this folder in Home Screen Manager** link under the games. Each can be switched off in **Folder options**. **Highlight Color**, in the row with **Sort by** on the folder page, sets the colour of the highlight around the selected game: **PS5 style** (the default, the moving ring the PS5's own Game Library uses), white, gold, PlayStation blue or one of the folder colours.
- **Sort by** is a drop-down: Name, Recently Used or Install Date, each ↑ or ↓, or **Custom**, the order set in the folder editor (the editor shows the folder's games first, with ▲▼ to move them). Sort by, View, Tiles per row / Columns and Highlight Color are kept for each folder on its own, on the console, so they are the same on the PS5 and on your phone, and backups keep them. **Default**, the first choice in each menu, goes back to the default folder settings. Moving games with ▲▼ in the editor switches the folder to **Custom** when you save. **Also use this color as background color inside this folder** (under the colour in the folder editor, not for PS5 style or no colour) gives the open folder a background in the folder's colour, in dark and light mode.
- A folder stays in the tab it was created in. The tab is chosen when you create the folder; the edit page has no tab choice. To have a folder in the other tab, create a new one there.
- Adding a tile goes through the console's installer, which usually takes about 10 seconds but can take up to about 100 seconds on newer firmware. The folder editor warns about this above its buttons, the menu shows **Creating folder…** and waits, and Home Screen Manager keeps answering meanwhile. During the install the console brings back the games hidden in folders; Home Screen Manager hides each one again right away. The new or changed folder shows without a home screen restart. Saving a folder without changing anything does nothing and says **Nothing was changed**.
- Editing a folder that already exists (name, colour, games, picture) is put straight into the home screen database whenever that is possible, which takes seconds. Creating a folder, changing its background, or a folder whose tile can't be updated that way, go through the installer.

## Wallpapers

Open **Wallpapers** to give many games the same background in one go. It shows what it will do first, makes a copy of the home screen database (`app.db.before-bulk`) before it writes anything, and restarts the home screen by itself when it is done, with a message and a counter while it runs.

Choose one picture (from a USB drive, your phone or PC, or the pictures folder). Home Screen Manager crops it to 16:9 from the middle, shows the result with warnings if it is small or not 16:9, and lists every game with a tick box and **Select all** / **Select none** buttons. The list is there as soon as you open the section, and nothing is ticked to begin with. Apps, folders and system tiles that can take a background are listed too. Games that have no background entry in the database can't take one and are skipped, and folders are not included. **Overwrite backgrounds I've already set** is off by default, so your own work is never undone by accident.

The picture is converted once for each file format and the result is shared between the games (linked when the drive allows it, copied when not), so a big library takes seconds to minutes, not hours. The log says how many files were linked and how many were copied. If the console's drive gets almost full, the job stops by itself and what is done stays. **Use the original for all** puts every original background back, with the same message and counter.

**Games without a background entry.** They are in the normal list like the others, and get your picture too when you tick them: HSM fills their empty slots in the home screen database, in the format the other tiles use in the same place (the log reports what it found and chose). They carry the note "game has no own wallpaper", because **Use the original** gives them back no wallpaper at all. System tiles (Game Library, Media Gallery and so on) are not included: the home screen does not keep a background that is given to them.

**Folders.** Your folders are listed as a group of their own, not ticked at the start (**Select all** includes them). One picture goes on every folder you tick, and all folders are registered with the console in one go, so it is quick. **Overwrite** and **Use the original** work for folders too.

**System tiles.** PlayStation Plus, PlayStation Store, TV & Video, Music, All Apps, Welcome, Game Library, Media Gallery, App Library, Share Play, Disc Player, Unsupported Disc and Remote Play (13 tiles) can take a background too, one by one (**Edit** next to the tile) or together with the rest. The console keeps these backgrounds as files in `/system_ex/vsh_asset`, so HSM writes its picture there in the same kind of file. The first time a tile is changed, its original file is copied to `/data/homescreenmanager/sysbg`, and **Use the original** puts that copy back byte for byte (**Use the original for all** also covers these). The home screen shows a new background after it restarts, and a change to these files may need a console restart on some firmware.

**Default background.** Below **Overwrite backgrounds I've already set** there is one more option, **Change default PS5 background**. It is the console's main background file (`bg_hub_default.dds.zst`, next to the system tile ones), the picture that every game and app without a background of its own shows, including the ones whose entries HSM can't fill. Tick it and press Apply to use your picture there. It works like a system tile: the original is kept, **Use the original for the selected** (with the option ticked) or **Use the original for all** puts it back byte for byte, and the home screen may need a restart to show it. It only appears if the console has that file.

**System tile pictures.** The picture of PlayStation Store, PlayStation Plus, Game Library, App Library, Media Gallery, Welcome, TV & Video, Music and All Apps can be changed in the editor like a game's (**Edit** next to the tile, only there, not in the bulk changer). These pictures are files of the console's (`icon0.png` inside the tile's own folder under `/system_ex/rnps/apps`, or under `/mnt/rnps/apps` on firmware that keeps a live copy, which is used first). The first time a tile is changed its own file is copied to `/data/homescreenmanager/sysicon`, and **Use the original for the selected** (with the option ticked) or **Use the original for all** puts it back byte for byte (**Use the original for all** covers these too). The home screen shows a new picture after it restarts.

## Animated Backgrounds

**Animated Backgrounds** plays a video as the background of the home screen. It is [LiveShell](https://github.com/ZiZc3/LiveShell) by ZiZc3, built into Home Screen Manager (only the parts it needs, with a few changes, see `third_party/animated_backgrounds`), so no separate payload is needed.

- **Videos.** Add up to 20 MP4 videos of up to 300 MB each from a PS5 USB drive or from your phone or PC. Each video is checked when it is added: up to 1080p (1920x1080), H.264 up to level 4.2 or HEVC up to level 4.1, 8-bit 4:2:0, not fragmented and not cut off. Anything else is refused with the reason. An upload must leave at least 2 GB free on the console. The videos are kept in `/data/homescreenmanager/animated_backgrounds/video`. A `/data/LiveShell` folder of the real LiveShell is never touched.
- **Start.** Tick **Show the animated background** for at least one user and press **Apply and enable background**. When Home Screen Manager starts, the animated background joins the home screen after the **Start-up delay** (None, 1 to 10 seconds in whole seconds, or 15 seconds to 5 minutes; 1 minute by default). It is handed to the ELF loader on port 9021, like a payload.
- **Users.** Each user has a box. Untick **Show the animated background** and that user sees the normal background. With the random video off, each user can have their own video, which plays when that user signs in.
- **Random video** picks a random video when Home Screen Manager starts and every time the home screen restarts (also after rest mode). Every user then gets the random video.
- **When a video ends:** play it again, the next video in order, or the next video shuffled (every video once before any repeats).
- **Hide in Settings** (on by default) shows the normal background there. **Hide while a game is open in the background** keeps the video off while a game is suspended. While you play, the video always stops.
- **Video sound** (0 to 100, 0 by default): at 0 your home screen music plays. Above 0 a video with sound plays its own sound and the home screen music stops while it plays.
- **Dim** (0 to 80 %, 25 % by default) makes the video darker. **Vignette** (0 to 100 %, off by default) darkens its edges.
- **Background type:** **Video** or **Zoom on game backgrounds**. With the zoom, no video plays: when you highlight a tile on the home screen, its background picture (also one set by Home Screen Manager) slowly zooms in and out, again and again. A tile without a background picture doesn't zoom. **Zoom depth** (5 to 30 %, 10 % by default) and **Zoom speed** (1 slowest to 10 fastest, 8 by default) are in Background Properties and change at once while the zoom runs. The users, Start-up delay, both Hide options, Dim and Vignette work for the zoom too.
- **Ken Burns effect** is a third background type: the same zoom, and the picture also moves in a random direction for each highlighted tile, never so far that its edge shows. **Pan distance** (50 to 100 %, 50 % by default) sets how far it pans; **Movement speed** sets the speed of the pan and zoom (it is the zoom's Zoom speed); Zoom depth is shared with the zoom.
- **Your own wallpaper for Zoom and Ken Burns:** with **Use this effect on your game and app wallpapers** the effect plays on the highlighted tile's own picture; with **Use this effect on your own uploaded wallpapers** it plays on a picture of yours, whatever tile is highlighted, and starts right away (no tile change needed). Add up to 20 wallpapers with **Choose from PS5 USB Drive** or **Browse this Device** (cropped to 16:9 like the bulk wallpapers, saved full size); each user can have their own, or tick **Use a random wallpaper every**: at every Home Screen Manager start and Apply, or, with a time set (5 to 120 minutes), also at the next game start, game close or folder opening once that time has run out. **Use the original** puts the effect back on your game and app wallpapers; your wallpapers stay in the list (each one is removed with its ×).
- **Random effect every:** picks one of the effects (Ken Burns, video, zoom) at every Home Screen Manager start and Apply, each once before a new round and never the same twice in a row. With a time set (5 to 120 minutes), the next game start, game close or folder opening after that time brings another effect. With the random wallpaper on, a new effect also brings a new wallpaper, and the wallpaper's time starts again.
- **Background Properties** (Video sound, Dim and Vignette) change at once while the video plays and are saved by themselves, no button needed. While no video plays, they can't be moved.
- **Apply and enable background** switches the animated background on, or passes changed settings to the running one without restarting the home screen. **Disable background** stops it and restarts the home screen once. Every setting stays, so **Apply and enable background** switches it back on as it was.
- **Safety.** It runs inside the home screen, which makes it the riskiest part of Home Screen Manager. If the home screen crashes twice right after it joins, it stops for good and you get a notification. If the real LiveShell is already running, Home Screen Manager doesn't start its own and the menu says so. Its own detailed log is `/data/homescreenmanager/animated_backgrounds/liveshell.log`. Home Screen Manager's log only gets a few lines.

## PS Store, PS+ and Welcome Hub Tiles

In the menu section **PS Store, PS+ and Welcome Hub Tiles**, the PlayStation Store, PlayStation Plus and Welcome tiles can be made to open something else: a link from the list, one you type (a web page, or a console link), or **Open any App or Game Installed on Your Console**, which lists what is installed so the tile opens the one you pick. An app that only opens a web page (PS4Mount or ShadowMount+, for example) is opened at its own address. The tile takes the name of what it opens, and the menu shows **Opens …** with that name. Press **Apply** to apply it; the home screen refreshes by itself. In Folders and Tiles these three tiles keep only their picture and background: the name comes from this section, and they can't be moved to another tab. A redirected one is listed with its own name and what it opens, for example "PlayStation Plus (opens Trophies)".

- **Also use its picture** (next to the list of apps and games) puts that app's or game's picture on the tile too. The picture is written into the tile's own picture file, the way you would replace it by hand, so the console can't put its own picture back during an install. The tile's own picture is kept and comes back when the tile opens something else or gets its own link back.
- **Clean up the Playstation Store background**, **Clean up the Playstation Plus background** and **Clean up the Welcome Hub background**: each tile has its own box, which takes the sign-in message and the sign in button off the screen behind that tile. It only works together with a link: choose a link, tick the box and press **Apply**. Untick it and press **Apply** to turn it off.
- **Show this tile on the home screen** (PlayStation Plus and Welcome): a console that was never signed in to PlayStation Network keeps these two tiles hidden. The tile is only shown together with a link (Welcome: or the widgets, see below): choosing a link ticks the box by itself, and going back to no link unticks it again. **Apply** then shows the tile with its link for every user the console has it for. A tile is never added. When every user already has the tile from the console itself, there is no box and the tile works like the Store tile. To take a shown tile away, press **Use the original**, which puts everything back. A shown tile is in Folders and Tiles, the editor and Wallpapers like the others, without a **Hide** button. When the console has no launch link for the tile, the section only says **This tile cannot be shown on your console** (with **Use the original** if Home Screen Manager showed it before).
- **Welcome** can be used in one of two ways, not both: the **Redirect Tile** box (a link and the clean-up, as above) or the **Welcome Hub Widgets (FW 10.00 and up)** box with **Display Welcome Hub Widgets**, which shows the tile with the Welcome Hub's own content. Choosing a link greys the widgets box out, and ticking the widgets greys the redirect box out. The widgets need a user that is activated and signed in (a real or a fake sign-in, see [Offline Account Activation](#offline-account-activation)); until then the box is greyed out. One **Apply** and one **Use the original** work for both boxes. While the widgets are on, the values the [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) writes are written too, and the tile's own values come back when they are off. If the console changes any of this, Home Screen Manager writes it again and the log says so.

The first time a tile is changed, what it held is saved, and **Use the original** (or Undo everything) puts the link, name, picture and clean-up back, even if the tile had no link at all. If the console wrote its own link back while Home Screen Manager wasn't running, Home Screen Manager puts yours back at the next start. This changes the console's own database: if a tile doesn't open any more, use the original. The idea comes from [JailbreakStore]by maj0r (MIT licence).

## Offline Account Activation

In **Advanced Settings**, **Offline Account Activation** has one box per user, with the user's profile picture (or the first letter of the name) and name:

- **Activate Account**: ticking it shows **Account ID:** with the ID that will be written: the user's own if it has one, or else one made from the user's name, the way [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr) does it. It can be changed (16 characters, 0-9 and a-f). **Activate** writes three values in the console's registry (the account number, the type and the flags). Some games and apps then treat the user as an activated profile. Once active, the box shows **Account Active** with a yellow tick, the ID is greyed out and the button is **Deactivate**, which puts the user's own values back. A user the console activated itself is shown as active and left alone.
- **Fake Sign-In** does what ProsperoMgr's fake sign-in does, but only in that user's own values: the sign-in values in the registry and the two files `config.dat` and `np/auth.dat` in the user's folder. It needs the account activated, and the console needs a restart afterwards. Once signed in, the box shows **Signed In** and the button is **Undo Fake Sign-In**, which puts everything back. While the user is fake signed in, **Deactivate** is greyed out. It works for any active account, also one activated outside Home Screen Manager.
- A pop-up says what was done, and **Undo everything I changed** also takes back every activation and fake sign-in.

Activating a user account changes the Account ID, and game saves, especially PS4 saves, could become unusable with the new ID. Deactivating puts the original ID back, or a save tool can rewrite the saves to the new ID.

## Home Screen Music

Plays your own song on the home screen. In the menu section **Home Screen Music**, pick a WAV or MP3 song from a USB drive or upload one from the device you are using (up to 100 MB). Home Screen Manager converts it to the console's music format (ATRAC9) itself, so you don't need to make an `.at9` file:

- the loudness is matched to the console's own music automatically, and a **volume** slider (about -12 dB to +12 dB, 0 by default) moves it from there. Changing the volume means converting the song again;
- songs longer than 5 minutes are cut at 5 minutes, then the music loops (the limit is one number, `MUSIC_MAX_SECONDS`, in `src/audioin.h`);
- mono and stereo songs are used as they are; a song with more channels is mixed down to stereo (the other speakers stay silent);
- the ends are faded briefly so the loop doesn't click, a **Preview** player plays the chosen song in the menu (if the browser can play it), and the menu shows the name, length, whether it was cut and the level that was picked, with a progress bar and a **Cancel** button;
- the result is decoded again and compared with the song before anything is replaced; if the check fails, the console goes to sleep during the job or it is cancelled, the console's file is left as it was.

Only `/system_ex/vsh_asset/bgm_home.at9` is touched, no other music or sound. The first time, the console's file is copied to `/data/homescreenmanager/music`, and **Use the original music** (and **Undo everything I changed**) puts it back byte for byte. If the file was changed by something else in the meantime (a firmware update, another tool), it is left alone and the menu tells you. If another tool, such as Prospero Themes, changed the music earlier, the "original" HSM keeps is that tool's file; HSM can't tell. The new music may only play after the home screen or the console has restarted. A game or app that has music of its own plays that music when you highlight it; the home screen music only plays on tiles without their own (this is the console's behaviour and has no setting). It is tested on firmware 13.60; other firmware versions may differ.

## System Font

Change the font the whole console draws its text with, from the *System Font* section of the menu.

- **Built-in fonts.** Ten fonts are included: Copperplate Gothic Bold, Black Ops One, Batman Forever Alternate, Mortal Kombat 4, Angry Birds, Shojumaru, Firecat, Distant Galaxy, God of War and Homoarakhn. They are listed A to Z, and each one is shown in its own typeface.
- **Console fonts.** Sony System Font Italic and Sony System Font Typewriter appear in the same list when all their files are on the console.
- **Your own font.** Add a `.ttf` or `.otf` file by choosing it from a PS5 USB drive or uploading it from this device (the upload is hidden in the PS5 browser). *Download a Font Collection* gets [font_collection.zip](https://raw.githubusercontent.com/lazyboy6791/PS5HomeScreenManager/main/assets/font_collection.zip) from the HSM repository on GitHub. Your own fonts stay in the list until you remove them.
- **Using a font.** Pick a font and press *Use this font*. The font in use is highlighted in gold with "Currently in use". The home screen refreshes by itself afterwards, or waits if "Make several changes before manually refreshing the home screen" is on.
- **Going back.** *Use the original font* puts the console's own fonts back. *Undo everything I changed* does this too.
- **Safety.**
  - Before the first change, HSM copies the console's own four fonts (SST-Light, -Roman, -Medium, -Bold) and never overwrites those copies.
  - The four new files are written completely under temporary names and only renamed into place when all of them are complete, so a failed write changes nothing.
  - The font drive is writable only for that moment.
  - After a change, HSM watches the home screen for 30 seconds. If it keeps restarting or stays gone, the original fonts are put back automatically and the menu says why.
  - If a system update already restored the original fonts, older copies are not put over them.
- **Limits.** The provided fonts were only tested on a console set to English. A font without the characters your language needs can leave characters missing or show no text; *Use the original font* fixes that. Font files can be up to 6 MB.
- **Licenses.** Only Black Ops One and Shojumaru (SIL Open Font License 1.1) and Firecat (public domain) are clearly free. What each file says is in `third_party/fonts/NOTICE.txt`.

## Profile Pictures

The **Profile Pictures** section changes the picture of any user on the console. Choose the user, pick a picture (upload one or take it from a USB drive), crop it square and save. Home Screen Manager writes the four `avatar` files the console keeps for the picture (`avatar64.dds` to `avatar440.dds`) into that user's folder under `/system_data/priv/cache/profile/`, and an `online.json` with the user name if there is none (the other picture files in that folder are only backed up and put back by **Use the original**, never changed). The console's own files are kept the first time; **Use the original** puts them back exactly, and **Undo everything** does it for every user. The console shows the new picture when the home screen comes back (the PlayStation button in a game, closing a game); a refresh or restart also does it. A user who is signed in to PSN may get the picture overwritten by the console again.

**Multiple Profile Pictures Playlist.** The lower part of the **Profile Pictures** section (**Multiple Profile Pictures Playlist**, the same layout as the single picture above it) is for this: **Add to the list** collects up to 12 pictures for a user (a cropped picture goes into the list at once; the × takes one out). Press **Use this playlist** and, with two or more pictures in the list, Home Screen Manager picks a random one at once and from then on quietly writes another one (picked at random: every picture of the list is shown once before any comes again) when Home Screen Manager starts and when a game starts. The console shows the new picture when the home screen comes back: the PlayStation button in the game, or closing it. No restart is needed. **Stop using this list and use the original picture** (or **Use the original picture** above) switches this off, puts the console's own picture back and keeps the list.

## Clean Up Game Names

Open **Clean Up Game Names** to tidy many names in one go. Tick the rules you want: remove &trade;, &reg; and &copy;, remove platform tags such as (PS4) and (PS5), clean up spaces, and **Fix capital letters**. Add your own words and phrases to remove, such as "Remastered", in any language, or add one of the suggestions with a tap.

**Fix capital letters** changes names that are all upper case or all lower case, so GOD OF WAR becomes God of War. In a name that has both cases it fixes only words of four or more capital letters (RESIDENT EVIL requiem becomes Resident Evil Requiem); shorter capital words such as GTA or NBA are left alone. Small words (a, an, and, as, at, but, by, for, in, nor, of, on, or, the, to, up, vs) stay small, except as the first or last word or right after a colon or dash. Roman numerals stay capitals, and words with digits are left as written. It is off until you tick it. Under **Keep name as intended** you list words that must keep the capitals you write, such as FIFA, NBA or inFAMOUS (suggestions are one tap away, and you can type your own); the spelling in your list wins. The list shows every name that would change, old next to new, with **Select all** and **Select none**. If two games would end up with the same name, you get a warning and they are not ticked. Names that would end up empty or longer than 64 characters are skipped.

**Names you've changed** lists every game whose name is changed, with the original, a label that says whether the cleanup or you (by hand) made the change, and a **Use the original** button on each (that one always goes back to the console's own name). In the preview, a game you renamed by hand before shows "Renamed by hand before", and it is still ticked so you can untick it.

**Use the original names** only undoes what the cleanup changed. If the cleanup had tidied a name you gave by hand, you get your own name back. Tick **Also names I changed by hand** next to the button to put every name back to the original. A line under the button says how many names it will put back. A copy of the database is made first, and the home screen restarts by itself when the names are saved.

Custom names, pictures and backgrounds stay in place: when the PS5 writes a game's own name back (it does that when you start the game), Home Screen Manager puts yours back within a moment.

## Start-Up Options

**Start-Up Options** decides what Home Screen Manager does when it starts: whether the menu opens in the PS5 browser or it just runs in the background. Pick one of three choices. The menu shows a short explanation under the one you have selected.

| Choice | What happens |
|---|---|
| **Open the menu** | The menu opens in the PS5 browser every time Home Screen Manager starts. |
| **Quiet when started by Autoload** | The first start after the PS5 turns on (started by Autoload) runs quietly in the background. Starting Home Screen Manager again from Payload Manager, or from its tile, opens the menu. |
| **Never open the menu** | Home Screen Manager always runs quietly. Open the menu from a phone or PC at `http://<PS5-IP>:9797`, or in the PS5 browser at `http://127.0.0.1:9797`. |

Below the three choices, the checkbox **Don't show the notification when Home Screen Manager starts** turns off the "Home Screen Manager is running" message the PS5 shows at every start, including the start at the jailbreak. Other messages (such as an update notice) are not affected.

**Quiet when started by Autoload** is the best choice if Home Screen Manager is in your Autoload list. Your folders, hidden tiles, names and pictures are applied at every start anyway, so the console doesn't need to open a browser each time it turns on.

## Export & Import

Open **Export & Import** in the menu to save everything Home Screen Manager manages in one file: your folders (with their pictures and backgrounds), the tiles you hid, custom names, pictures and backgrounds, the home screen order and the settings. Your games are not in it.

- **Export to USB drive** writes `HomeScreenManager-backup-<date>.zip` to the top of a drive. **Download to this phone or PC** saves the same file there.
- **Import** reads a backup from a USB drive or from your phone or PC, shows what is in it, and only changes anything after you confirm. Folders are added next to the ones you have, the hidden tiles and custom names, pictures and backgrounds are restored, and your saved order and settings are replaced by the backup's. Games that aren't installed are skipped.
- Creating folders uses the console's installer, so an import can take up to about 10 minutes depending on your firmware. The menu shows a timer and which folder it is on, and the home screen refreshes by itself at the end.

## Playstation 5 App

The `ps5app/` folder holds a small PS5 app (title ID PPSA97979) that starts Home Screen Manager and opens its menu, so it has a tile of its own on the home screen. It is a source package: build it on Linux or WSL with `ps5app/build.sh` (see `ps5app/README.txt`). To update the app, build and install a new version of it.

## Names, pictures and backgrounds

Press **Edit** next to any game, app or system tile:

- **Name:** type a new name, up to 64 characters.
- **Picture:** choose a picture. Tick **Keep see-through parts transparent** to keep a PNG's transparent areas. Otherwise they get a dark background.
- **Background:** choose a wide picture. Home Screen Manager saves it in the same size and format as the game's own background, so the home screen reads it the same way. Saving takes up to 10 seconds.

Each part has a **Use the original** button. The game's own files are never touched: Home Screen Manager only changes what the home screen shows, and it saves every original first.

<details>
<summary><b>Pictures guide</b></summary>

<br>

**Where pictures come from.** Home Screen Manager copies the picture it uses, so you can unplug the drive afterwards.

- **USB drive:** put pictures anywhere on the drive (up to four folders deep), then press **Choose from PS5 USB Drive**. PS5 screenshots show up too.
- **Phone or PC:** open the menu at `http://<PS5-IP>:9797` and use the file picker.
- **FTP:** put pictures in `/data/homescreenmanager/pictures`.

| | |
|---|---|
| Formats | PNG, JPG, BMP, GIF, TGA (up to 32 MB). Convert HEIC and WebP to JPG first. |
| Icons | Square, 512&times;512 or bigger. Other shapes are cropped from the middle. |
| Backgrounds | Wide, 16:9, ideally 3840&times;2160. Other shapes are cropped from the middle. |
| Phone photos | Turned upright automatically. |
| GIFs | The first frame is used. Home screen tiles can't play animation. |

</details>

## Rearrange Tiles and Folders

The PS5 sorts each tab by most-recently-played and has no manual reorder. The home-screen list shows your tiles in that same order, and lets you set your own instead.

1. Use the **▲ / ▼** arrows on any tile to move it earlier or later on its tab (hidden tiles stay greyed at the end).
2. Press **Save order**, then **Refresh home screen now**.
3. **Automatic order** goes back to the PS5's recency sort.

Because the PS5 re-sorts by recency, Home Screen Manager re-applies your order every time it runs, so **add it to Autoload** to keep it. Everything is saved and fully reversible.

## Keep folders first

Turn on **Keep folders first** (in **Folder and Tile Options**) and your folders stay in the first spots of their tab, ahead of every game and app, even after you play something else. Folders still reorder among themselves: the one you open moves to the front of the folders (when you also have a saved order, it moves to the front a moment later, when Home Screen Manager next looks). A game that is running stays in front of the folders until you close it. A hidden game (one inside a folder, say) also stays on screen while it runs, so you can close it from the home row, and is hidden again after you close it (**Show a running game** in **Tile hiding options** turns that off). Home Screen Manager keeps this in place while it's running, so **add it to Autoload**. Switch it off and the PS5's own order comes back. Press **Refresh home screen now** (or open and close any game) to see a change.

**Other apps that change the home screen.** Apps such as PS4 Mount or ShadowMountPlus re-register games, and the console then reshuffles tiles while they work: folders can show up on the Media tab and hidden games can appear for a moment. Home Screen Manager waits until the other app is done (a missing folder tile is only reinstalled after it has been missing for 45 seconds and the home screen database has been quiet for 30 seconds), then puts everything back by itself. It does not restart the home screen, so open and close any game or folder to redraw it sooner.

## Renamed from Home Hider

This project used to be called **Home Hider**. The first time the renamed version starts, it moves its data folder from `/data/homehider` to `/data/homescreenmanager`: it copies everything (settings, original database backup, pictures, log), checks every file, and only then removes the old folder. If anything goes wrong it keeps working from the old folder and says so in the log. Your folders, hidden tiles and update setup keep working. The ids of your folder tiles (`HHFD…`) and the internal code names did not change. A Payload Manager or Autoload entry that still says `HomeHider.elf` keeps working and is updated in place.

## Updating

Home Screen Manager does not update itself. **Update Settings** in the menu can look on GitHub (when you open that section, and when it starts if the start-up switch is on) and shows a notice when a newer version exists. To update, download the new release from GitHub and load it the way you loaded the first one (Payload Manager, or the app from `ps5app/`).

## Undo

| To undo | Do this |
|---|---|
| One tile | **Show**, or **Edit > Use the original…** |
| Everything you hid | **Advanced Settings > Show everything I hid** |
| Everything Home Screen Manager changed | **Advanced Settings > Undo everything I changed**. Takes back folders, moved tiles, order, hidden tiles, pictures, backgrounds and names, and leaves the rest of the database alone |
| The whole database (last resort) | **Advanced Settings > Restore original backup**, then restart the PS5. Games deleted since the backup can come back as blank tiles that only Safe Mode > Rebuild Database removes |
| Without the jailbreak | Safe Mode > **Rebuild Database** |

The first-run backup of the home-screen database is kept in `/data/homescreenmanager/backup/app.db.original`.

<details>
<summary><b>Troubleshooting</b></summary>

<br>

| Problem | Fix |
|---|---|
| A change doesn't show | Hiding and folders: open and close any game, or restart. Names, pictures and backgrounds: **Refresh home screen now**. |
| A folder shows "can't connect" | Home Screen Manager isn't running. Start it, or add it to Autoload. |
| A web app in a folder shows "can't connect" | The payload behind it (for example, Payload Manager) isn't running. |
| The menu opens at Autoload | **Start-Up Options > Quiet when started by Autoload**. |
| "Choose from PS5 USB Drive" finds nothing | Use exFAT or FAT32, keep pictures within four folders of the top, and press **Refresh**. |
| A background "can't be written yet" | That game uses an unusual texture format. |
| "Port 9797 is busy" | Restart the PS5 and launch Home Screen Manager again. |
| Anything else | **Advanced Settings > Diagnostics** shows a log of every step, and lists of the tiles and directories that are not games, and **Download the log** saves it as a text file. Please include it when you open an issue. |

</details>

<details>
<summary><b>Questions</b></summary>

<br>

**Does it delete anything?** No. Hidden games stay installed, and every original value is saved so it can be put back.

**Do changes survive without the jailbreak?** Yes. Only a system update or Rebuild Database can undo them, and Home Screen Manager puts them back the next time it runs.

**Can GIFs or backgrounds animate?** No. Tile pictures and backgrounds are still pictures.

**Why can't Game Library and App Library be hidden?** The home screen adds those two tiles itself.

**Can I use it from my phone?** Yes. Open `http://<PS5-IP>:9797` on any device in the same network.

</details>

## Building from source

See [BUILDING.md](BUILDING.md). It covers the PS5 build, the desktop test suite (`make test`) and how the home-screen changes work.

## Credits

- [HomeHider](https://github.com/Euphoric-Dev/HomeHider) by Euphoric-Dev: developer of the original HomeHider on which this project is based upon
- [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) by John Törnblom
- [Payload Manager](https://github.com/itsPLK/ps5-payload-manager) by itsPLK
- Home-screen research: [PS5-TabShifter](https://github.com/xvvulcanvx/PS5-TabShifter), [psgfx](https://github.com/elripalda/psgfx), [PS5 Art Swap](https://github.com/griches/PS5_ArtSwap) and the [PS5 Developer Wiki](https://www.psdevwiki.com/ps5/Title_ID)
- [SQLite](https://sqlite.org) and [stb](https://github.com/nothings/stb) (public domain)
- Home screen music: the ATRAC9 encoder is a C port of the one in [Prospero Themes](https://github.com/Darkatek7/ProsperoThemes) by Darkatek7 (GPL-3.0-or-later), itself a port of the encoder by [Blaze414](https://github.com/Blaze414/ps5-theme) (GPL-3.0-or-later), which builds on [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9) by Alex Barney (MIT). MP3 files are read with [minimp3](https://github.com/lieff/minimp3) by Lieff (CC0)
- [JailbreakStore](https://github.com/notmaj0r/JailbreakStore) (MIT) and [ProsperoMgr](https://github.com/notmaj0r/ProsperoMgr) (GPL-3.0) by notmaj0r
- [Welcome Hub Activator](https://github.com/ghost1372/WelcomeHubActivator) by ghost1372 (MIT) for the Welcome tile values
- Animated Backgrounds: [LiveShell](https://github.com/ZiZc3/LiveShell) by ZiZc3 (GPL-3.0), built with parts of [OnionHEN](https://github.com/aydencharles/onionHEN) (GPL-3.0)
- [PS5 Custom Tool Manager](https://github.com/NikoBellikJR31/PS5-Custom-Tool-Manager-) by NikoBellikJR31 for showing that the font drive can be changed
- [PS3 Ultimate Toolbox](https://github.com/DeViL303/PS3_Ultimate_Toolbox) by DeViL303 for the font collection

## License

Copyright © 2026 lazyboy6791. Home Screen Manager is a modified version of [HomeHider](https://github.com/Euphoric-Dev/HomeHider) by Euphoric-Dev (GPL-3.0), changed and renamed in 2026.

Home Screen Manager is free software under the **GNU General Public License v3.0** (see [LICENSE](LICENSE)).

<div align="center">
<sub>Use at your own risk. Home Screen Manager only changes the home-screen layout, keeps backups, and can undo everything it does.</sub>
</div>
