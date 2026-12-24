#!/usr/bin/env bash
# Builds the Home Screen Manager app (a PS5 title folder) with ps5-native-app-boilerplate, fetched at a
# pinned commit (the same one Breeze uses). Run on Linux or WSL after `make` has made ../HomeScreenManager.elf.
#
#   native-app/build.sh                    -> native-app/build/HSMA00001 and its .zip
#   native-app/build.sh deploy <PS5 IP>    -> also copies it to /data/homebrew over FTP
#
# The kit's scripts don't take spaces in paths, so it is built in $HSM_APP_WORK (default
# ~/.cache/hsm-app), not in the repository. Needs the kit's host packages (git, make, python3 with venv,
# clang 18, lld 18, curl, wget, unzip), see its README.
set -euo pipefail

kit_url=${HSM_KIT_URL:-https://github.com/Phononenom/ps5-native-app-boilerplate.git}
kit_rev=44ae1dab529654eac795d2a7c4f5a0425102b8d7

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo=$(dirname -- "$here")
work=${HSM_APP_WORK:-$HOME/.cache/hsm-app}
kit=$work/kit

[[ -f $repo/HomeScreenManager.elf ]] || {
    echo "HomeScreenManager.elf is missing: run make in the repository first" >&2
    exit 2
}

if [[ ! -d $kit/.git ]]; then
    mkdir -p "$work"
    git -c core.autocrlf=false -c core.eol=lf clone -q "$kit_url" "$kit"
fi
if [[ $(git -C "$kit" rev-parse HEAD) != "$kit_rev" ]]; then
    git -C "$kit" fetch -q origin
    git -C "$kit" checkout -q --detach "$kit_rev"
fi

# Our files beside the kit's own.
rm -rf "$kit/hsm"
mkdir -p "$kit/hsm/assets"
cp -r "$here/src" "$here/sce_sys" "$kit/hsm/"
cp "$repo/HomeScreenManager.elf" "$kit/hsm/assets/HomeScreenManager.elf"

# contentVersion in PlayStation format, raised with every release: 2.2.5 -> 02.002.005
version=$(sed -n 's/.*HH_VERSION *"\(.*\)".*/\1/p' "$repo/src/hider.h" | head -1)
param_version=$(echo "$version" | awk -F. '{printf "%02d.%03d.%03d", $1, $2, $3}')
sed -i "s/\"contentVersion\": *\"[^\"]*\"/\"contentVersion\": \"$param_version\"/" "$kit/hsm/sce_sys/param.json"

bash "$kit/tools/validate-assets.sh" "$kit/hsm/sce_sys"

vars=(APP_SOURCE_DIR=hsm/src APP_PARAM=hsm/sce_sys/param.json
      APP_SCE_SYS=hsm/sce_sys APP_ASSETS=hsm/assets)
if [[ ${1:-} == deploy ]]; then
    [[ -n ${2:-} ]] || { echo "usage: native-app/build.sh deploy <PS5 IP>" >&2; exit 2; }
    make -C "$kit" "${vars[@]}" deploy PS5_HOST="$2"
else
    make -C "$kit" "${vars[@]}"
fi

title=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["titleId"])' "$here/sce_sys/param.json")
rm -rf "$here/build"
mkdir -p "$here/build"
cp -r "$kit/dist/$title" "$kit/dist/$title.zip" "$here/build/"
echo "App folder: native-app/build/$title"
