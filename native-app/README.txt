Home Screen Manager as an installable PS5 app
=============================================

What it is
  A small native app (title id PPSA97979). Opening its tile starts Home Screen Manager: if the payload is not
  running, the app sends its own copy of HomeScreenManager.elf to the ELF loader (port 9021), waits for it,
  and opens the menu in the browser. ShadowMount+ mounts the folder like any game because it has an eboot.bin
  (the earlier test tiles had none, which ShadowMount+ requires).

Trace
  Every launch writes one line per step to /data/homescreenmanager/hsm_launcher.txt (started afresh each time): whether Home Screen Manager
  answered, which payload was chosen, the result of sending it to the loader, how long it took to come up, and the last
  step before the app ended. If the console shows an app error, the last line shows how far the launcher got.

How it is built
  It uses ps5-native-app-boilerplate by BlackBearReloaded (GPL-3.0-or-later), fetched at a pinned commit by
  build.sh, the same way the Breeze app does it. Our own files are:
    src/main.cpp       the launcher
    sce_sys/           param.json and icon0.png (512x512 PNG, required by the kit)
  HomeScreenManager.elf is copied in as /app0/assets/HomeScreenManager.elf at build time.

Build (Linux or WSL, with the kit's host packages: git, make, python3 + venv, clang 18, lld 18, curl, wget, unzip)
  1. make                       in the repository folder (builds ../HomeScreenManager.elf)
  2. native-app/build.sh        -> native-app/build/PPSA97979 and PPSA97979.zip
     native-app/build.sh deploy <PS5 IP>   also copies the folder to /data/homebrew over FTP (port 2121)

Install: copy the PPSA97979 folder to /data/homebrew/ (ShadowMount+ must be running), or send the .zip to a store.
  ShadowMount+ scans /data/homebrew, /data/etaHEN/games, /mnt/ext0, /mnt/ext1 and /mnt/usb0 to /mnt/usb7 (each
  bare or followed by /homebrew or /etaHEN/games).
  The console does not start an app whose eboot.bin is not executable. If the tile appears but does not start,
  make eboot.bin executable (mode 0777): some FTP clients drop the mode when they copy it.

Store notes
  - The catalog (ps5-homebrew-catalog) wants: a native app with its own title id, a .zip of the app folder
    attached to a tagged GitHub release, contentVersion raised in every release (build.sh derives it from the
    Home Screen Manager version), a square 512x512 icon, a public repository.
  - RecompStore's format rules could not be read from their submit page: ask them.
  - The title id PPSA97979 is not used by any app in the catalog (checked 17 Nov 2026); the stores say first come, first served.

Kit source: build.sh fetches ps5-native-app-boilerplate at one pinned commit (44ae1da). The original
BlackBearReloaded repository is no longer public, so it uses the public copy Phononenom/ps5-native-app-boilerplate,
which holds that same commit (authored by BlackBearReloaded). Set HSM_KIT_URL to use another copy. The kit is GPL-3.0-or-later and
generates its own libc.prx loader shim (no Sony files).

Tools on Ubuntu 22.04 / elementary OS 7 (the kit needs clang 18, which that release does not have by default):
  wget -qO- https://apt.llvm.org/llvm-snapshot.gpg.key | sudo tee /etc/apt/trusted.gpg.d/apt.llvm.org.asc
  echo "deb http://apt.llvm.org/jammy/ llvm-toolchain-jammy-18 main" | sudo tee /etc/apt/sources.list.d/llvm-18.list
  sudo apt update && sudo apt install clang-18 lld-18 git make ninja-build ccache cmake python3-venv curl wget unzip
On Ubuntu 24.04 the same packages come from the normal repositories. build.sh then needs: ./build.sh

Updates: HSM no longer updates itself. The tile starts the copy bundled in the app. (A file left in /data/homescreenmanager/HomeScreenManager.elf
by an older HSM that updated itself is still used if its version is newer than the bundled one.)
The bundled copy only changes when you build and install a new app version.
