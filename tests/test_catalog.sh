#!/usr/bin/env bash
# Checks payloads.json/icons.json and scripts/update-catalog.sh against a fake release (no network).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir -p "$T/scripts"
cp "$ROOT/scripts/update-catalog.sh" "$T/scripts/"; cp "$ROOT/payloads.json" "$ROOT/icons.json" "$T/"
printf 'fake elf' > "$T/HomeScreenManager.elf"
(cd "$T" && { shasum -a 256 HomeScreenManager.elf 2>/dev/null || sha256sum HomeScreenManager.elf; }) > "$T/HomeScreenManager.elf.sha256"
"$T/scripts/update-catalog.sh" someone/PS5HomeScreenManager v9.9 "$T/HomeScreenManager.elf.sha256" 2030-01-02 master
if "$T/scripts/update-catalog.sh" someone/x 9.9 "$T/HomeScreenManager.elf.sha256" 2>/dev/null; then echo "FAIL: tag without v accepted"; exit 1; fi
python3 -I - "$T" <<'PY'
import json, sys, hashlib, os
d = sys.argv[1]
cat = json.load(open(os.path.join(d, "payloads.json")))
icons = json.load(open(os.path.join(d, "icons.json")))["icons"]
p = cat["payloads"][0]
want = {"filename": "HomeScreenManager.elf", "version": "v9.9", "last_update": "2030-01-02",
        "checksum": hashlib.sha256(b"fake elf").hexdigest(),
        "url": "https://github.com/someone/PS5HomeScreenManager/releases/download/v9.9/HomeScreenManager.elf",
        "source": "https://github.com/someone/PS5HomeScreenManager/releases",
        "details_url": "https://raw.githubusercontent.com/someone/PS5HomeScreenManager/master/README.md"}
bad = {k: (p.get(k), v) for k, v in want.items() if p.get(k) != v}
assert not bad, bad
for k in ("id", "name", "description", "category", "author", "icon_key"): assert p.get(k), k
assert cat["icons_url"] == "icons.json" and icons[p["icon_key"]].startswith("data:image/jpeg;base64,")
print("catalog test: OK")
PY
