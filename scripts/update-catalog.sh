#!/usr/bin/env bash
# Updates payloads.json (the Payload Manager custom repository, see CUSTOM_REPOSITORIES.md of itsPLK/ps5-payload-manager)
# for the release that was just published: version, file name, download URL, date, SHA-256 and the repository links.
#   scripts/update-catalog.sh <owner/name> <tag, e.g. v2.4> <file with "sha256  HomeScreenManager.elf"> [<date YYYY-MM-DD>] [<branch>]
# Run by the Release workflow; works in forks too, because the repository comes from GITHUB_REPOSITORY.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
REPO="${1:?usage: update-catalog.sh <owner/name> <tag> <sha256 file> [date] [branch]}"
TAG="${2:?tag missing}"
SHAFILE="${3:?sha256 file missing}"
DATE="${4:-$(date -u +%F)}"
BRANCH="${5:-main}"
SHA="$(cut -d' ' -f1 "$SHAFILE")"
python3 -I - "$ROOT/payloads.json" "$REPO" "$TAG" "$DATE" "$SHA" "$BRANCH" <<'PY'
import json, re, sys
path, repo, tag, date, sha, branch = sys.argv[1:7]
if not re.fullmatch(r"[0-9a-f]{64}", sha): sys.exit("bad SHA-256: " + sha)
if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repo): sys.exit("bad repository: " + repo)
if not re.fullmatch(r"v[0-9][0-9.]*", tag): sys.exit("bad tag (expected v<version>): " + tag)
if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", date): sys.exit("bad date: " + date)
with open(path, encoding="utf-8") as f: cat = json.load(f)
p = next(x for x in cat["payloads"] if x["id"] == "homescreenmanager")
name = "HomeScreenManager.elf"  # the updater looks for this name; keep it without a version
p.update(filename=name, version=tag, last_update=date, checksum=sha,
         url="https://github.com/%s/releases/download/%s/%s" % (repo, tag, name),
         source="https://github.com/%s/releases" % repo,
         details_url="https://raw.githubusercontent.com/%s/%s/README.md" % (repo, branch))
with open(path, "w", encoding="utf-8") as f: json.dump(cat, f, indent=2, ensure_ascii=False); f.write("\n")
PY
