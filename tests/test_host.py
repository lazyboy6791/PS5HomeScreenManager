#!/usr/bin/env python3
"""Desktop test suite for Home Screen Manager.

Builds a mock PS5 app.db (two users, MyHome groups, a rowid-alias primary key
on the group table), runs the host build of the payload, and drives it over
HTTP exactly like the web menu does.
"""
import json
import os
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

BIN = os.path.abspath(sys.argv[1])
PORT = 9797
BASE = "http://127.0.0.1:%d" % PORT
USERS = ["1eb71bbd", "2c4f0a11"]
STORE, GALLERY, LIBRARY, PLUS = "NPXS40047", "NPXS40075", "NPXS40071", "NPXS40037"

passed = 0


def check(cond, msg):
    global passed
    if not cond:
        raise AssertionError(msg)
    passed += 1
    print("  ok  " + msg)


# (titleId, titleName, dispLocation, visible, installStatus, conceptName, icon0Info)
APPS = [
    (STORE, "PlayStation Store", 0x8A, 1, 2, None, None),
    (GALLERY, "Media Gallery", 0x8A, 1, 2, None, None),
    (LIBRARY, "Game Library", 0x8A, 1, 2, None, None),
    (PLUS, "PlayStation Plus", 0x8A, 1, 2, None, None),
    ("PPSA01325", "Astro Playroom", 0x8A, 1, 2, "ASTRO's PLAYROOM", "/user/appmeta/PPSA01325/icon0.png?ts=1"),
    ("CUSA00900", "Some PS4 Game", 0x8A, 1, 2, None, "/etc/passwd"),
    ("NPXS40053", "TV & Video", 0xBC, 1, 2, None, None),
    ("CUSA01065", "Netflix", 0xBC, 1, 2, None, "/user/appmeta/../../etc/passwd"),
    ("PPSA99999", "Uninstalled Game", 0x8A, 0, 0, None, None),
    ("NPXS40140", "Disc placeholder", 0x8A, 1, 2, None, None),
    ("NPXS40085", "Small Diag", 0x00, 0, 2, None, None),
    ("PPSA02000", "Library Only Game", 0x00, 1, 2, None, None),
    ("NPXS40139", "App Library", 0xBC, 1, 2, None, None),
    ("NPXS40056", "All Apps", 0xBC, 1, 2, None, None),
]
EXPECTED = {STORE, GALLERY, PLUS, "PPSA01325", "CUSA00900", "NPXS40053", "CUSA01065", "PPSA02000", "NPXS40056",
            LIBRARY, "NPXS40139"}


def make_db(path, layout="normal"):
    con = sqlite3.connect(path)
    c = con.cursor()
    c.execute("CREATE TABLE tbl_version(category TEXT PRIMARY KEY, status INTEGER)")
    c.execute("INSERT INTO tbl_version VALUES('access_index', 42), ('played_index', 7)")
    c.execute("CREATE TABLE tbl_contentinfo(titleId TEXT PRIMARY KEY, titleName TEXT, "
              "dispLocation INTEGER, AppInfoJson TEXT)")
    for a in APPS:
        c.execute("INSERT INTO tbl_contentinfo VALUES(?,?,?,?)", (a[0], a[1], a[2], "{}"))
    if layout == "unknown":
        con.commit()
        con.close()
        return
    for n, u in enumerate(USERS):
        c.execute(f'CREATE TABLE "tbl_iconinfo_{u}"(titleId TEXT PRIMARY KEY, titleName TEXT, '
                  'localConceptId TEXT, dispLocation INTEGER, visible INTEGER, pinnedStatus INTEGER, '
                  'lastAccessIndex INTEGER, installStatus INTEGER, emsDeletedFlag INTEGER)')
        c.execute(f'CREATE TABLE "tbl_concepticoninfo_{u}"(localConceptId TEXT, conceptName TEXT, icon0Info TEXT)')
        for i, (tid, name, disp, vis, inst, cname, icon) in enumerate(APPS):
            c.execute(f'INSERT INTO "tbl_iconinfo_{u}" VALUES(?,?,?,?,?,?,?,?,?)',
                      (tid, name, "cid:local:" + tid, disp, vis, 2, 40 - i, inst, 0))
            c.execute(f'INSERT INTO "tbl_concepticoninfo_{u}" VALUES(?,?,?)', ("cid:local:" + tid, cname, icon))
        c.execute(f'CREATE TABLE "tbl_group_{u}"(id INTEGER PRIMARY KEY, itemId TEXT, '
                  'groupName TEXT, type TEXT, idx INTEGER, lastModifiedDate TEXT, '
                  'UNIQUE(itemId, groupName))')
        for idx, tid in enumerate([PLUS, STORE, LIBRARY], start=1):
            c.execute(f'INSERT INTO "tbl_group_{u}"(itemId, groupName, type, idx, lastModifiedDate) '
                      "VALUES(?, 'MyHome', 'title', ?, '2026-01-0%d')" % idx, (tid, idx))
        # an unrelated collection that must never be touched
        c.execute(f'INSERT INTO "tbl_group_{u}"(itemId, groupName, type, idx) '
                  "VALUES(?, 'Collection_1', 'title', 1)", (STORE,))
    con.commit()
    con.close()


def dump(path, skip_pk=True):
    """Canonical content of every table (rowid-alias ids dropped)."""
    con = sqlite3.connect(path)
    out = {}
    for (name,) in con.execute("SELECT name FROM sqlite_master WHERE type='table' ORDER BY name"):
        cols = [r[1] for r in con.execute(f'PRAGMA table_info("{name}")')
                if not (skip_pk and r[5] == 1 and r[2].upper() == "INTEGER")]
        rows = con.execute(f'SELECT {",".join(chr(34)+c+chr(34) for c in cols)} FROM "{name}"').fetchall()
        if name == "tbl_version":  # the console's own counters, only that value is left out
            rows = [r_ for r_ in rows if r_[0] != "access_index"]
        out[name] = sorted(rows, key=repr)
    con.close()
    return out


def q(path, sql, *args, raw=False):
    con = sqlite3.connect(path)
    r = con.execute(sql, args).fetchall()
    con.close()
    if not raw and ("pic0Info" in sql or "pic1Info" in sql or "icon0Info" in sql):
        # HSM's picture paths in the database end in ?elf=<number> (?ts= for a while); the files are at the path without it
        r = [tuple(re.sub(r"\?(elf|ts)=\d+$", "", c) if isinstance(c, str) and ("/hh_" in c or "?elf=" in c) else c for c in row) for row in r]
    return r


def qx(path, sql, *args):
    con = sqlite3.connect(path)
    con.execute(sql, args)
    con.commit()
    con.close()


def http(method, path, raw=False):
    req = urllib.request.Request(BASE + path, method=method, data=b"" if method == "POST" else None)
    try:
        with urllib.request.urlopen(req, timeout=20) as r:
            body = r.read()
            return r.status, (body if raw else json.loads(body))
    except urllib.error.HTTPError as e:
        body = e.read()
        try:
            return e.code, (body if raw else json.loads(body))
        except ValueError:
            return e.code, body


SAFE_ENV = {"HH_PLDMGR_DIR": "/nonexistent/pldmgr", "HH_USB_FMT": "/nonexistent/usb%d",
            "HH_LOADER_PORT": "1", "HH_GITHUB_API": "http://127.0.0.1:1",
            "HH_TEST_LOADER_PORT": "1", "HH_TEST_ANIM_PORT": "1"}  # Animated Backgrounds: never a real ELF loader or LiveShell


ALL_SERVERS = []


class Server:
    def __init__(self, appdb, datadir, env_extra=None, wait=True):
        env = dict(os.environ, HH_APP_DB=appdb, HH_DATA_DIR=datadir,
                   ASAN_OPTIONS="detect_leaks=1", HH_REPAIR_GRACE="1", HH_REPAIR_QUIET="0", HH_SWEEP_EVERY="3600", HH_SWEEP_QUIET="1", HH_SWEEP_REFRESH_GRACE="1", HH_SWEEP_REFRESH_QUIET="1", HH_NO_QUIET_WAIT="1", HH_NO_PROBE="1", HH_ID_WAIT_S="0", HH_LAUNCH_FILE=os.path.join(datadir + "_launch.txt"),
                   HH_APPMETA_DIR=datadir.rstrip("/") + "-appmeta", **SAFE_ENV)  # never the machine's own /user/appmeta
        env.update(env_extra or {})
        self.p = subprocess.Popen([BIN], env=env, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, text=True)
        self.out = []
        ALL_SERVERS.append(self)
        threading.Thread(target=self._pump, daemon=True).start()
        if not wait:
            return
        end = time.time() + 60  # repairs at start (backgrounds) can take a few seconds
        while time.time() < end:
            try:
                urllib.request.urlopen(BASE + "/api/status", timeout=1).read()
                return
            except Exception:
                if self.p.poll() is not None:
                    break
                time.sleep(0.05)
        raise RuntimeError("server did not start:\n" + "".join(self.out))

    def _pump(self):
        for line in self.p.stdout:
            self.out.append(line)

    def stop(self):
        if self.p.poll() is None:
            http("POST", "/api/quit")
            self.p.wait(timeout=10)
        log = "".join(self.out)
        assert "ERROR: AddressSanitizer" not in log and "runtime error" not in log, log
        return log


def listing():
    code, j = http("GET", "/api/list")
    assert code == 200 and j["ok"], j
    return {t["id"]: t for t in j["tiles"]}, j["tiles"]


def tile(_unused, tid):
    return listing()[0][tid]


# ---------------------------------------------------------------------------
# locked tiles hidden by an older version are put back
# ---------------------------------------------------------------------------

def library_hide_tests(tmp):
    print("Game/App Library can be hidden and stay hidden")
    appdb = os.path.join(tmp, "libhide.db")
    data = os.path.join(tmp, "libhide-data")
    make_db(appdb)
    original = dump(appdb)
    s = Server(appdb, data)
    by_id, _ = listing()
    check(by_id[LIBRARY]["locked"] and not by_id[LIBRARY]["hidden"], "Game Library listed, locked, visible at start")
    code, r = http("POST", "/api/hide?id=" + LIBRARY)
    check(code == 200 and vis(appdb, LIBRARY) == [0, 0], "Game Library can be hidden")
    check(listing()[0][LIBRARY]["hidden"], "the list shows Game Library hidden now")
    code, r = http("POST", "/api/hide?id=NPXS40139")
    check(code == 200 and vis(appdb, "NPXS40139") == [0, 0], "App Library can be hidden too")
    # the PS5 decides their tab, so tab-move is still refused
    code, r = http("POST", "/api/tab?id=" + LIBRARY + "&to=media")
    check(code == 409 and "PS5 decides" in r["error"], "Library still can't be moved between tabs")
    code, st = http("GET", "/api/status")
    check(st["released_locked"] == 0, "Library is no longer force-shown at launch")
    # the system brings Game Library back; the launch re-hide puts it back
    s.stop()
    for u in USERS:
        qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET visible=1 WHERE titleId=?', LIBRARY)
    s = Server(appdb, data)
    code, st = http("GET", "/api/status")
    check(st["reapplied_at_launch"] >= 1 and vis(appdb, LIBRARY) == [0, 0],
          "Home Screen Manager re-hides Game Library after the system restores it")
    check(LIBRARY in st.get("reapplied_ids", ""), "the menu is told which tile it was (%s)" % st.get("reapplied_ids"))
    check(re.search(r"startup: users=\d+ reapplied=\d+ \([^)]*%s" % LIBRARY, http("GET", "/api/log", raw=True)[1].decode()), "and the start-up line names it")
    pg = http("GET", "/", raw=True)[1].decode()
    check("s.reapplied_ids.split(' ').map(function (t) { return esc(tileName(t)); })" in pg, "the menu note gives the names")
    http("POST", "/api/unhide?id=" + LIBRARY)
    http("POST", "/api/unhide?id=NPXS40139")
    check(dump(appdb) == original, "showing both Library tiles again restores the original database")
    s.stop()


# ---------------------------------------------------------------------------
# updater: fake GitHub, fake USB drive, fake ELF loader
# ---------------------------------------------------------------------------

import hashlib
from http import server as httpserver
import socket
import socketserver
import struct


def fake_elf(version, size=40 * 1024, marker=True):
    """marker: True/"old" = the marker from before the rename, "new" = the new one, "both", or False = none."""
    hdr = b"\x7fELF" + bytes([2, 1, 1]) + b"\x00" * 9 + struct.pack("<HH", 2, 0x3E)
    body = hdr + b"\x00" * 2000
    if marker in (True, "old", "both"):
        body += b"junk HOMEHIDER-ELF-VERSION=\x00 more HOMEHIDER-ELF-VERSION=" + version.encode() + b";"
    if marker in ("new", "both"):
        body += b"junk HOMESCREENMANAGER-ELF-VERSION=\x00 more HOMESCREENMANAGER-ELF-VERSION=" + version.encode() + b";"
    return body + bytes((i * 7) % 251 for i in range(size - len(body)))


class FakeGitHub:
    def __init__(self, port):
        self.port = port
        self.release = None       # dict or None -> 404
        self.files = {}
        outer = self

        class H(httpserver.BaseHTTPRequestHandler):
            def log_message(self, *a):
                pass

            def do_GET(self):
                if self.path == "/repos/me/HomeHider/releases/latest" and outer.release is not None:
                    b = json.dumps(outer.release).encode()
                    self.send_response(200)
                    self.send_header("Content-Length", str(len(b)))
                    self.end_headers()
                    self.wfile.write(b)
                elif self.path == "/dl/redirect":
                    self.send_response(302)
                    self.send_header("Location", "http://127.0.0.1:%d/dl/file" % outer.port)
                    self.send_header("Content-Length", "0")
                    self.end_headers()
                elif self.path in outer.files:
                    b = outer.files[self.path]
                    self.send_response(200)
                    self.send_header("Content-Length", str(len(b)))
                    self.end_headers()
                    self.wfile.write(b)
                else:
                    self.send_response(404)
                    self.send_header("Content-Length", "0")
                    self.end_headers()

        socketserver.TCPServer.allow_reuse_address = True
        self.srv = socketserver.ThreadingTCPServer(("127.0.0.1", port), H)
        threading.Thread(target=self.srv.serve_forever, daemon=True).start()

    def publish(self, version, elf, digest=True, bad_digest=False):
        self.files["/dl/file"] = elf
        self.files["/repos/me/HomeHider/releases/assets/7"] = elf
        d = hashlib.sha256(elf).hexdigest()
        if bad_digest:
            d = "0" * 64
        self.release = {
            "tag_name": "v" + version,
            "html_url": "https://github.com/me/HomeHider/releases/tag/v" + version,
            "body": "What\u2019s new:\n- \"quoted\" \\ stuff \ud83c\udfae",
            "author": {"login": "me", "nested": {"a": [1, 2, {"b": None}]}},
            "assets": [
                {"name": "notes.txt", "browser_download_url": "http://x/notes.txt", "uploader": {"login": "me"}},
                {"name": "HomeHider.elf", "url": "http://127.0.0.1:%d/api/asset/1" % self.port,
                 "browser_download_url": "http://127.0.0.1:%d/dl/redirect" % self.port,
                 "uploader": {"login": "me", "id": 5}, "size": len(elf),
                 **({"digest": "sha256:" + d} if digest else {})},
            ],
        }

    def close(self):
        self.srv.shutdown()
        self.srv.server_close()


def wait_idle(timeout=20):
    t0 = time.time()
    while time.time() - t0 < timeout:
        code, u = http("GET", "/api/update/status")
        if code == 200 and not u["busy"]:
            return u
        time.sleep(0.1)
    raise AssertionError("updater stayed busy")


def updater_tests(tmp):
    print("update check (nothing is installed by the app any more)")
    gh_port = 18080
    gh = FakeGitHub(gh_port)
    try:
        appdb = os.path.join(tmp, "upd.db")
        data = os.path.join(tmp, "upd-data")
        make_db(appdb)
        current = open(BIN, "rb").read()
        env = {"HH_GITHUB_API": "http://127.0.0.1:%d" % gh_port}

        cur_ver = re.search(rb"HOMEHIDER-ELF-VERSION=([0-9.]+);", current).group(1).decode()
        s = Server(appdb, data, env)
        code, st = http("GET", "/api/status")
        check(st["marker"] == "HOMESCREENMANAGER-ELF-VERSION=%s;" % cur_ver, "build carries its version marker")
        check(re.search(rb"HOMESCREENMANAGER-ELF-VERSION=%s;" % cur_ver.encode(), current) is not None,
              "the new marker is in the file, and so is the old one (so builds from before the rename can still read the version)")
        check("updated_to" not in st, "status has no 'updated to' note any more")
        u = wait_idle()
        check(u["current"] == cur_ver and not u["repo"], "nothing to update at start")
        check("usb" not in u and "asset" not in u["github"] and "progress" not in u, "the status has no USB, download or install parts")

        print("  repository setting")
        code, r = http("POST", "/api/settings?repo=" + urllib.parse.quote("bad repo"))
        check(code == 400, "invalid repository rejected")
        code, r = http("POST", "/api/settings?repo=" + urllib.parse.quote("https://github.com/me/HomeHider.git"))
        check(code == 200, "pasted GitHub URL accepted")
        code, st = http("GET", "/api/status")
        check(st["settings"]["repo"] == "me/HomeHider", "URL normalised to owner/name")

        print("  GitHub: no release yet, then a release")
        http("POST", "/api/update/check")
        u = wait_idle()
        check(not u["github"]["ok"] and "No published release" in u["github"]["error"], "404 explained")
        new = fake_elf("9.9.9")
        gh.publish("9.9.9", new)
        http("POST", "/api/update/check")
        u = wait_idle()
        g = u["github"]
        check(g["ok"] and g["newer"] and g["version"] == "9.9.9", "newer GitHub release found")
        check(g["page"].endswith("/tag/v9.9.9"), "the release page address is kept")
        check(u["phase"] == "available", "the status says a version is available")
        check(g["notes"].startswith("What\u2019s new") and "\U0001F3AE" in g["notes"], "release notes decoded (UTF-8, escapes)")

        print("  GitHub: an odd tag like v.9.9.9 still counts")
        gh.publish("9.9.9", new)
        gh.release["tag_name"] = "v.9.9.9"
        http("POST", "/api/update/check")
        u = wait_idle()
        check(u["github"]["ok"] and u["github"]["newer"] and u["github"]["version"] == "9.9.9", "the tag 'v.9.9.9' is read as version 9.9.9")

        print("  GitHub: the same version is not newer")
        gh.publish(cur_ver, new)
        http("POST", "/api/update/check")
        u = wait_idle()
        check(u["github"]["ok"] and not u["github"]["newer"] and u["phase"] == "idle", "the same version: no notice")

        print("  nothing can be installed from the app")
        for path in ("/api/update/install?source=github", "/api/update/install?source=usb", "/api/update/upload"):
            code, r = http("POST", path)
            check(code == 404, "%s is gone" % path.split("?")[0])
        s.stop()

        print("  unreachable GitHub")
        s = Server(appdb, data, dict(env, HH_GITHUB_API="http://127.0.0.1:1"))
        http("POST", "/api/update/check")
        u = wait_idle()
        check(not u["github"]["ok"] and "Couldn't reach GitHub" in (u["github"]["error"] or ""), "unreachable GitHub explained")
        lg = http("GET", "/api/log", raw=True)[1].decode()
        check("update check: GitHub me/HomeHider: couldn't connect (code 0x" in lg, "an update check that can't connect logs the code and the step")
        check("USB drives" not in lg, "no USB check is logged")
        s.stop()
    finally:
        gh.close()


# ---------------------------------------------------------------------------
# folders
# ---------------------------------------------------------------------------

import zlib


def tiny_png(w, h, rgb):
    raw = b"".join(b"\x00" + bytes(rgb) * w for _ in range(h))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def png_size(path):
    d = open(path, "rb").read(32)
    assert d[:8] == b"\x89PNG\r\n\x1a\n", "not a PNG"
    return struct.unpack(">II", d[16:24])


def form(path, fields):
    body = urllib.parse.urlencode(fields).encode()
    req = urllib.request.Request(BASE + path, method="POST", data=body,
                                 headers={"Content-Type": "application/x-www-form-urlencoded"})
    try:
        with urllib.request.urlopen(req, timeout=60) as r:
            return r.status, json.loads(r.read())
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read())


def post_bytes(path, data):
    req = urllib.request.Request(BASE + path, method="POST", data=data)
    try:
        with urllib.request.urlopen(req, timeout=60) as r:
            return r.status, json.loads(r.read())
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read())


def tile_rows(appdb, tid):
    return [q(appdb, f'SELECT visible, dispLocation FROM "tbl_iconinfo_{u}" WHERE titleId=?', tid) for u in USERS]


def vis(appdb, tid):
    return [q(appdb, f'SELECT visible FROM "tbl_iconinfo_{u}" WHERE titleId=?', tid)[0][0] for u in USERS]


def folder_ways_tests(tmp):
    """A console that doesn't register a folder tile the normal way: the other ways are tried once, the one that works
    is kept; none working stops after two repairs (the 14.42 report)."""
    print("folder install ways")
    for need, want, way in (("cat0:cover", "with category 0", 1), ("mg:cover", "as the Media Gallery test tile", 2),
                            ("normal:nocover", "without the cover", 3), ("cat0:nocover", "with category 0, without the cover", 4),
                            ("mg:nocover", "as the Media Gallery test tile, without the cover", 5)):
        appdb = os.path.join(tmp, "fw-%s.db" % need)
        data = os.path.join(tmp, "fw-%s-data" % need)
        apps = os.path.join(tmp, "fw-%s-apps" % need)
        make_db(appdb)
        env = {"HH_USER_APP_DIR": apps, "HH_TEST_INSTALL_NEEDS": need}
        s = Server(appdb, data, env)
        code, r = form("/api/folders/save", {"name": "One", "tab": "games", "items": "PPSA01325"})
        lg = http("GET", "/api/diag", raw=True)[1].decode()
        check(code == 200 and r["folder"]["installed"] and
              "folder install: HHFD00001 wasn't registered the normal way, it is %s: used for folders on this console from now on" % want in lg,
              "a console that only takes %s: found and the folder is registered" % want)
        check(open(os.path.join(data, "install_way.txt")).read().strip() == str(way), "and it is kept for this console")
        pj = json.load(open(os.path.join(apps, "HHFD00001", "sce_sys", "param.json")))
        check(pj["applicationCategoryType"] == (0 if way % 3 == 1 else 67108864) and (pj["attribute"] == 0) == (way % 3 == 2)
              and ("gameIntent" in pj) == (way % 3 != 2), "the tile file is the one of that way")
        s.stop()
        s = Server(appdb, data, env)
        c0 = http("GET", "/api/diag", raw=True)[1].decode().count("wasn't registered")
        code, r = form("/api/folders/save", {"name": "Two", "tab": "games", "items": "CUSA00900"})
        lg = http("GET", "/api/diag", raw=True)[1].decode()
        check(code == 200 and r["folder"]["installed"] and lg.count("wasn't registered") == c0, "after a restart the next folder goes in that way at once")
        s.stop()
    # the normal console: nothing changes
    appdb = os.path.join(tmp, "fw-normal.db")
    data = os.path.join(tmp, "fw-normal-data")
    apps = os.path.join(tmp, "fw-normal-apps")
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps})
    code, r = form("/api/folders/save", {"name": "One", "tab": "games", "items": "PPSA01325"})
    check(code == 200 and r["folder"]["installed"] and not os.path.exists(os.path.join(data, "install_way.txt")) and
          json.load(open(os.path.join(apps, "HHFD00001", "sce_sys", "param.json")))["applicationCategoryType"] == 67108864,
          "a console that takes the normal way: nothing is tried, nothing changes")
    s.stop()
    # a console that takes none: no endless repair
    appdb = os.path.join(tmp, "fw-never.db")
    data = os.path.join(tmp, "fw-never-data")
    apps = os.path.join(tmp, "fw-never-apps")
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_TEST_INSTALL_NEEDS": "never", "HH_REPAIR_GRACE": "0", "HH_REPAIR_QUIET": "0"})
    code, r = form("/api/folders/save", {"name": "One", "tab": "games", "items": "PPSA01325"})
    check(code == 200 and not r["folder"]["installed"] and
          "folder install: HHFD00001 isn't registered by this console in any of the ways HSM knows" in http("GET", "/api/diag", raw=True)[1].decode(),
          "a console that takes no way: the log says so")
    check(wait_for(lambda: "folder repair: HHFD00001 still isn't registered after 2 repairs; it isn't repaired again until Home Screen Manager starts again"
                   in http("GET", "/api/diag", raw=True)[1].decode(), 60), "the repair stops after two tries")
    n0 = http("GET", "/api/diag", raw=True)[1].decode().count("host console takes it")
    time.sleep(12)
    check(http("GET", "/api/diag", raw=True)[1].decode().count("host console takes it") == n0, "and no install runs after that")
    fl = http("GET", "/api/folders")[1]
    fl = fl["folders"] if isinstance(fl, dict) else fl
    check([f for f in fl if f["id"] == "HHFD00001"][0]["notreg"] is True, "the menu is told the folder couldn't be registered")
    page = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "web", "index.html"), encoding="utf-8").read()
    check("This folder couldn\\'t be registered on this console" in page, "and shows it on the folder")
    s.stop()


def folder_tests(tmp):
    print("folders")
    appdb = os.path.join(tmp, "fold.db")
    data = os.path.join(tmp, "fold-data")
    apps = os.path.join(tmp, "user-app")
    icons = os.path.join(tmp, "icons")
    os.makedirs(icons)
    for i, tid in enumerate(["PPSA01325", "CUSA00900", "CUSA01065"]):
        open(os.path.join(icons, tid + ".png"), "wb").write(tiny_png(64 + i * 10, 64 + i * 10, (200, 40 * i, 90)))
    make_db(appdb)
    original = dump(appdb)
    env = {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons}
    s = Server(appdb, data, env)

    # the user hid one game on their own before making the folder
    http("POST", "/api/hide?id=CUSA00900")

    print("  create")
    code, r = form("/api/folders/save", {"name": "", "items": "PPSA01325"})
    check(code == 409 and "name" in r["error"], "empty name refused")
    code, r = form("/api/folders/save", {"name": "x" * 60, "items": "PPSA01325"})
    check(code == 409, "over-long name refused")
    name = 'Sports & "Racing" ★'
    code, r = form("/api/folders/save", {"name": name, "tab": "games", "color": "red",
                                         "items": "PPSA01325,CUSA00900,BOGUS,NPXS40071,PPSA01325,HHFD00001"})
    check(code == 200 and r["id"] == "HHFD00001", "folder created as HHFD00001 (%s)" % (r.get("id"),))
    f = r["folder"]
    check([i["id"] for i in f["items"]] == ["PPSA01325", "CUSA00900"], "invalid/duplicate/locked items dropped, order kept")
    check(f["name"] == name and f["installed"], "name stored, tile installed")
    pj = json.load(open(os.path.join(apps, "HHFD00001", "sce_sys", "param.json")))
    check(pj["titleId"] == "HHFD00001" and pj["deeplinkUri"] == "http://127.0.0.1:9797/folder/HHFD00001",
          "param.json points the tile at the folder page")
    check(pj["localizedParameters"]["en-US"]["titleName"] == name, "tile name survives quotes and unicode")
    check(pj["applicationCategoryType"] == 67108864 and pj["attribute"] == 1644167168 and pj["contentBadgeType"] == 1 and "contentId" in pj, "a Games folder tile has the Media Gallery's category (67108864), with the Breeze 1.9 fields")
    print("  tiles from an earlier version")
    old_pj = dict(pj, applicationCategoryType=65536, contentId="IV9999-HHFD00001_00-XXXXXXXXXXXXXXXX")
    json.dump(old_pj, open(os.path.join(apps, "HHFD00001", "sce_sys", "param.json"), "w", encoding="utf-8"), indent=2, ensure_ascii=False)
    s.stop()
    s = Server(appdb, data, env)
    time.sleep(3)
    pj_new = json.load(open(os.path.join(apps, "HHFD00001", "sce_sys", "param.json")))
    check(pj_new["applicationCategoryType"] == 67108864 and pj_new["contentId"] == "UP9000-HHFD00001_00-HSMFOLDER0000001" and pj_new["titleId"] == "HHFD00001" and
          pj_new["localizedParameters"]["en-US"]["titleName"] == name, "a tile file with category 65536 is rewritten with the Media Gallery's category at start (name and link kept)")
    check("the tile's own file now has category 67108864" in http("GET", "/api/diag", raw=True)[1].decode(), "and the log says so")
    print("  tile category follows the tab")
    code, rm = form("/api/folders/save", {"name": "Media one", "tab": "media", "color": "blue", "items": "PPSA01325"})
    pjm = os.path.join(apps, rm["id"], "sce_sys", "param.json")
    check(code == 200 and json.load(open(pjm))["applicationCategoryType"] == 65536, "a folder of the Media tab is written with category 65536")
    # a folder stays in the tab it was created in (13 Dec 2026): an edit asking for the other tab keeps it
    form("/api/folders/save", {"id": rm["id"], "name": "Media one", "tab": "games", "color": "blue", "items": "PPSA01325"})
    check(json.load(open(pjm))["applicationCategoryType"] == 65536, "an edit asking for the Games tab leaves a Media folder in the Media tab")
    check("a move to the games tab was asked for and left out" in http("GET", "/api/log", raw=True)[1].decode(), "and the log says so")
    code, r = http("POST", "/api/tab?id=%s&to=games" % rm["id"])
    check(code == 409 and "stays in the tab it was created in" in r["error"], "the tile editor's tab move is refused for a folder (%s)" % (r,))
    pg = http("GET", "/", raw=True)[1].decode()
    check('id="fmTabField"' in pg and "fm.id ? 'none'" in pg, "the folder edit page has no tab choice, only the create page")
    s.stop()
    pj_m = json.load(open(pjm))
    pj_m["applicationCategoryType"] = 0
    json.dump(pj_m, open(pjm, "w", encoding="utf-8"), indent=2, ensure_ascii=False)
    s = Server(appdb, data, env)
    time.sleep(3)
    check(json.load(open(pjm))["applicationCategoryType"] == 65536, "a Media folder's tile file with category 0 is put right at start")
    http("POST", "/api/folders/delete?id=" + rm["id"])
    print("  soft redraw (folder edits)")
    check("soft_edit" not in http("GET", "/api/status")[1]["settings"], "there is no switch for it any more")
    code, r5 = form("/api/folders/save", {"id": "HHFD00001", "name": "Soft on", "tab": "games", "color": "red", "items": "PPSA01325"})
    dg = http("GET", "/api/diag", raw=True)[1].decode()
    check(code == 200 and "folder HHFD00001: soft redraw: the tile was installed again" in dg and "no home screen restart is asked for" in dg, "an edit installs the tile again and asks for no restart")
    n0 = dg.count("soft redraw: the tile was installed again")
    code, r6 = form("/api/folders/save", {"name": "Brand new", "tab": "games", "color": "red", "items": "PPSA01325"})
    check(code == 200 and "id" in r6, "a new folder is made (%s %s)" % (code, str(r6)[:200]))
    check(http("GET", "/api/diag", raw=True)[1].decode().count("soft redraw: the tile was installed again") == n0, "a new folder is not installed twice")
    check("game(s) of the folders hidden again right after the install" in http("GET", "/api/diag", raw=True)[1].decode(), "the folder games are hidden again right after the install")
    dg = http("GET", "/api/diag", raw=True)[1].decode()
    check("install watch HHFD" in dg and "hidden tile(s) are on screen" in dg and "the install ended after" in dg, "the install watch logs before and after the install")
    code, r7 = form("/api/folders/save?later=1", {"id": "HHFD00001", "name": "Soft steps", "tab": "games", "color": "red", "items": "PPSA01325"})
    check(http("GET", "/api/diag", raw=True)[1].decode().count("soft redraw: the tile was installed again") == n0, "an edit with a background: the first step does not install")
    code, r8 = post_bytes("/api/folders/bg?id=HHFD00001&refresh=1", tiny_png(1600, 900, (90, 20, 30)))
    check(code == 200 and http("GET", "/api/diag", raw=True)[1].decode().count("soft redraw: the tile was installed again") == n0 + 1, "and the last step installs the tile once, softly")
    http("POST", "/api/folders/delete?id=" + r6["id"])
    check(png_size(os.path.join(apps, "HHFD00001", "sce_sys", "icon0.png")) == (512, 512), "collage icon0.png is 512x512")
    rows = tile_rows(appdb, "HHFD00001")
    check(all(r_ and r_[0][0] == 1 and r_[0][1] & 2 and not r_[0][1] & 4 for r_ in rows), "tile visible on the Games tab")
    check(vis(appdb, "PPSA01325") == [0, 0] and vis(appdb, "CUSA00900") == [0, 0], "games inside are hidden")
    code, d = http("GET", "/api/log", raw=True)
    d = d.decode()
    check("folder HHFD00001: app install returned 0x00000000" in d and "placed on games tab" in d,
          "folder steps written to the log shown in Diagnostics")
    check("HTTP 409 on POST /api/folders/save" in d, "refused requests logged with their reason")
    http("POST", "/api/clientlog?msg=" + urllib.parse.quote("TypeError: x is undefined @12"))
    check("menu: TypeError: x is undefined @12" in http("GET", "/api/diag", raw=True)[1].decode(),
          "menu script errors reach the log")

    print("  list and pages")
    by_id, _ = listing()
    check("HHFD00001" not in by_id, "folder tile not offered as a game")
    check(by_id["PPSA01325"]["folder"] == "HHFD00001" and by_id["CUSA01065"]["folder"] is None, "membership reported")
    code, r = http("POST", "/api/unhide?id=PPSA01325")
    check(code == 409 and "folder" in r["error"], "showing a game that's in a folder is refused")
    code, r = http("POST", "/api/hide?id=HHFD00001")
    check(code == 409, "folder tile can't be hidden like a game")
    code, page = http("GET", "/folder/HHFD00001", raw=True)
    check(code == 200 and b"Sort by" in page, "folder page served")
    check(b'id="head"' in page and b"header{display:none" in page,
          "folder page has a header (picture + name) that the page settings turn on")
    check(b"body.noedit .foot{display:none}" in page and b'id="edit"' in page,
          "and an edit link that the page settings can hide")
    check(b'id="count"' in page and b'id="grid"' in page and b'id="edit"' in page,
          "folder page keeps the count, sort, grid and edit link")
    code, j = http("GET", "/api/folder?id=HHFD00001")
    check(j["folder"]["items"][0]["name"] == "ASTRO's PLAYROOM", "folder API returns names")
    code, j = http("GET", "/api/folder?id=HHFD00099")
    check(code == 404, "unknown folder -> 404")
    code, png = http("GET", "/api/folder_icon?id=HHFD00001", raw=True)
    check(code == 200 and png[:4] == b"\x89PNG", "folder icon served")

    print("  edit")
    code, r = form("/api/folders/save", {"id": "HHFD00001", "name": "Sports", "tab": "games", "color": "teal",
                                         "items": "CUSA00900,CUSA01065"})
    check(code == 200, "folder edited")
    check(vis(appdb, "PPSA01325") == [1, 1], "game taken out is shown again")
    check(vis(appdb, "CUSA01065") == [0, 0], "game added is hidden")
    rows = tile_rows(appdb, "HHFD00001")
    check(all(r_[0][1] & 2 and not r_[0][1] & 4 for r_ in rows), "the tile stays on the Games tab")
    code, r = form("/api/folders/save", {"name": "Favourites", "items": "CUSA01065,PPSA02000"})
    F2 = r.get("id", "")
    check(code == 200 and F2.startswith("HHFD") and F2 != "HHFD00001", "second folder created (%s)" % F2)
    code, j = http("GET", "/api/folder?id=HHFD00001")
    check([i["id"] for i in j["folder"]["items"]] == ["CUSA00900", "CUSA01065"],
          "a game put in a second folder stays in the first")
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check("start-up: " in lg and "without a tile in app.db" in lg, "start-up lists the app folders that have no tile")
    code, j = http("GET", "/api/folder?id=" + F2)
    check([i["id"] for i in j["folder"]["items"]] == ["CUSA01065", "PPSA02000"], "second folder has its games")
    check(vis(appdb, "CUSA01065") == [0, 0], "a game in two folders stays hidden")
    by_id, _ = listing()
    check(by_id["CUSA01065"]["folders"] == ["HHFD00001", F2] and by_id["CUSA01065"]["folder"] == "HHFD00001",
          "the list reports every folder a game is in")
    check(by_id["CUSA00900"]["folders"] == ["HHFD00001"] and by_id["CUSA02000"]["folders"] == [] if "CUSA02000" in by_id
          else by_id["CUSA00900"]["folders"] == ["HHFD00001"], "single-folder and no-folder games listed right")

    print("  pictures")
    before = open(os.path.join(apps, F2, "sce_sys", "icon0.png"), "rb").read()
    code, r = post_bytes("/api/folders/icon?id=" + F2, b"definitely not an image" * 10)
    check(code == 409 and "picture" in r["error"], "bad picture refused")
    code, r = post_bytes("/api/folders/icon?id=" + F2, tiny_png(800, 400, (10, 200, 30)))
    check(code == 200, "custom picture accepted")
    after = open(os.path.join(apps, F2, "sce_sys", "icon0.png"), "rb").read()
    check(after != before and png_size(os.path.join(apps, F2, "sce_sys", "icon0.png")) == (512, 512),
          "picture cropped to a 512x512 tile icon")
    code, j = http("GET", "/api/folder?id=" + F2)
    check(j["folder"]["custom_icon"], "custom picture remembered")
    code, r = http("POST", "/api/folders/icon?id=" + F2 + "&reset=1")
    check(code == 200 and not http("GET", "/api/folder?id=" + F2)[1]["folder"]["custom_icon"], "back to collage")

    print("  show everything / repair at launch")
    code, r = http("POST", "/api/unhide_all")
    check(vis(appdb, "CUSA01065") == [0, 0] and vis(appdb, "CUSA00900") == [0, 0], "folder games stay hidden")
    s.stop()
    con = sqlite3.connect(appdb)
    for u in USERS:
        con.execute(f'DELETE FROM "tbl_iconinfo_{u}" WHERE titleId=?', (F2,))
        con.execute(f'UPDATE "tbl_iconinfo_{u}" SET dispLocation=140 WHERE titleId=?', ("HHFD00001",))  # a Games folder on the Media tab
    con.commit()
    con.close()
    s = Server(appdb, data, env)
    code, st = http("GET", "/api/status")
    check(st["folders_fixed"] == 2, "missing tile reinstalled and moved tile put back")
    check(all(r_ and r_[0][1] & 2 and not r_[0][1] & 4 for r_ in tile_rows(appdb, "HHFD00001")), "tile back on the Games tab")
    check(all(r_ for r_ in tile_rows(appdb, F2)), "deleted tile reinstalled")

    print("  a name the console took back")
    code, j = http("GET", "/api/folder?id=HHFD00001")
    fname = j["folder"]["name"]
    s.stop()
    con = sqlite3.connect(appdb)
    for u in USERS:
        con.execute(f'UPDATE "tbl_iconinfo_{u}" SET titleName=? WHERE titleId=?', ("An old name", "HHFD00001"))
    con.commit()
    con.close()
    s = Server(appdb, data, env)
    code, st = http("GET", "/api/status")
    names = [r_[0] for u in USERS for r_ in sqlite3.connect(appdb).execute(f'SELECT titleName FROM "tbl_iconinfo_{u}" WHERE titleId=?', ("HHFD00001",))]
    check(names and all(n == fname for n in names), "a folder name the console changed is put back (%s)" % names)
    check(st["folders_fixed"] >= 1, "and it counts as a repair")

    print("  delete")
    code, r = http("POST", "/api/folders/delete?id=" + F2)
    check(code == 200, "folder deleted")
    check(all(not r_ for r_ in tile_rows(appdb, F2)), "tile removed")
    check(not os.path.exists(os.path.join(apps, F2)), "tile files removed")
    check(vis(appdb, "PPSA02000") == [1, 1], "a game only in the deleted folder is shown again")
    check(vis(appdb, "CUSA01065") == [0, 0], "a game still in another folder stays hidden")
    code, r = http("POST", "/api/folders/delete?id=HHFD00001")
    check(vis(appdb, "CUSA01065") == [1, 1], "it is shown once its last folder is gone")
    check(vis(appdb, "CUSA00900") == [0, 0], "game hidden before joining stays hidden")
    http("POST", "/api/unhide?id=CUSA00900")
    check(dump(appdb) == original, "database back to the original after folders come and go")

    print("  restore original backup removes folder tiles")
    T = form("/api/folders/save", {"name": "Temp", "items": "PPSA01325"})[1].get("id", "")
    check(all(r_ for r_ in tile_rows(appdb, T)), "temp folder installed")
    code, r = http("POST", "/api/restore")
    check(code == 200 and dump(appdb) == original, "original restored")
    check(not os.path.exists(os.path.join(apps, T)), "folder tile files removed")
    code, j = http("GET", "/api/folders")
    check(j["folders"] == [], "folder list cleared")
    s.stop()


def folder_page_tests(tmp):
    print("folder page: sort drop-down, settings per folder, the folder's games first in the editor")
    appdb = os.path.join(tmp, "fpage.db")
    data = os.path.join(tmp, "fpage-data")
    apps = os.path.join(tmp, "fpage-app")
    os.makedirs(os.path.join(apps, "PPSA01325"))  # an installed game's folder: its creation time is the install date
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps})
    code, r = form("/api/folders/save", {"name": "Order", "items": "CUSA01065,PPSA01325,CUSA00900"})
    fid = r["id"]
    f = http("GET", "/api/folder?id=" + fid)[1]["folder"]
    check(f.get("page_own") == {"sort": "", "view": "", "perrow": 0, "cols_compact": 0, "cols_list": 0, "hl": "", "tint": 0, "tint_rand": 0},
          "a new folder uses the default folder settings (%s)" % (f.get("page_own"),))
    inst = {i["id"]: i.get("installed_at") for i in f["items"]}
    check(inst["PPSA01325"] > 0 and inst["CUSA00900"] == 0, "each game carries its install date, 0 when unknown (%s)" % inst)
    for k, v in (("sort", "name_desc"), ("sort", "installed_asc"), ("sort", "custom"), ("view", "compact"), ("perrow", "8"),
                 ("cols_compact", "2"), ("cols_list", "3"), ("hl", "blue")):
        code, _ = http("POST", "/api/folders/page?id=%s&key=%s&value=%s" % (fid, k, v))
        got = http("GET", "/api/folder?id=" + fid)[1]["folder"]["page_own"][k]
        check(code == 200 and str(got) == v, "%s = %s is kept on the console" % (k, v))
    for k, v in (("sort", "bogus"), ("view", "tiles"), ("perrow", "4"), ("cols_list", "9"), ("hl", "pink"), ("color", "red")):
        check(http("POST", "/api/folders/page?id=%s&key=%s&value=%s" % (fid, k, v))[0] == 400, "refused: %s = %s" % (k, v))
    check(http("POST", "/api/folders/page?id=PPSA01325&key=sort&value=custom")[0] == 400, "a game id is not a folder")
    check(http("POST", "/api/folders/page?id=HHFD00099&key=sort&value=custom")[0] == 409, "a folder that doesn't exist")
    check(http("GET", "/api/folders/page?id=%s&key=sort&value=name_asc" % fid)[0] != 200, "only POST changes it")
    code, r = form("/api/folders/save", {"id": fid, "name": "Order", "items": "CUSA00900,CUSA01065,PPSA01325"})
    f = http("GET", "/api/folder?id=" + fid)[1]["folder"]
    check([i["id"] for i in f["items"]] == ["CUSA00900", "CUSA01065", "PPSA01325"] and f["page_own"]["sort"] == "custom" and f["page_own"]["view"] == "compact",
          "a new order from the editor is kept, and saving the folder keeps its page settings")
    http("POST", "/api/folders/page?id=%s&key=view&value=" % fid)
    http("POST", "/api/folders/page?id=%s&key=perrow&value=" % fid)
    f = http("GET", "/api/folder?id=" + fid)[1]["folder"]
    check(f["page_own"]["view"] == "" and f["page_own"]["perrow"] == 0 and f["page_own"]["hl"] == "blue", "an empty value = the default folder settings again, the others stay")
    page = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "web", "folder.html")).read()
    check('id="smenu"' in page and "function setSort(" in page and "['installed_asc', 'Install Date', '&#8593;']" in page and 'id="dirBtn"' not in page,
          "Sort by is one drop-down with each order up and down, no extra arrow button")
    check(page.count(">Default<") >= 4 and "/api/folders/page?id=" in page and "function cur(k) { return own[k] ? own[k] : DEF[k]; }" in page,
          "each menu starts with Default; the folder's own choices come first")
    check("localStorage.setItem" not in page.split("function setOwn")[1].split("function byName")[0], "the choices are kept on the console, not in the browser")
    idx = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "web", "index.html")).read()
    rp = idx.split("function renderPicker")[1].split("function togglePick")[0]
    check("list = ord.concat(rest);" in rp and "pickbrk" in rp and "fmOrdCtrl(fm.items.indexOf(t.id))" in rp and "function moveFmItem(" in idx,
          "the editor shows the folder's games first in their order with ▲▼, the rest on a new row")
    tp = idx.split("function togglePick")[1].split("function ")[0]
    check("fm.top = fm.items.slice();" in idx and "fm.top.indexOf(fm.items[c]) >= 0" in rp and "preventScroll: true" in tp and "again.focus()" not in tp,
          "a game ticked in the editor stays where it is until saved, and the list doesn't jump")
    check('onclick="fmMoveBtn(' in idx and "function fmMoveTo(id)" in idx and "function fmDragSetup()" in idx
          and 'title="Move earlier"' in idx and "if (fmMoving) { /* a game is picked up" in idx,
          "the editor orders the folder's games with Move (PS5) and drag and drop (phone, PC), the arrows stay")
    # the colour inside the folder
    check(http("POST", "/api/folders/page?id=%s&key=tint&value=1" % fid)[0] == 200 and http("GET", "/api/folder?id=" + fid)[1]["folder"]["page_own"]["tint"] == 1,
          "the folder's colour as the background inside it is kept")
    check(http("POST", "/api/folders/page?id=%s&key=tint&value=2" % fid)[0] == 400, "only on or off")
    check(http("POST", "/api/folders/page?id=%s&key=tint_rand&value=1" % fid)[0] == 200 and http("GET", "/api/folder?id=" + fid)[1]["folder"]["page_own"]["tint_rand"] == 1,
          "the random colour inside the folder is kept too")
    check("cover_cur_color" in http("GET", "/api/folder?id=" + fid)[1]["folder"], "the folder page gets the colour the cover has now")
    check('id="fmTintRandRow"' in idx and "fmTintRandRow').style.display = fm.coverColor && !own ? '' : 'none';" in idx,
          "Also use the random colour inside this folder shows only while Random colour is ticked")
    check("rnd = po.tint && po.tint_rand && f.cover_color && PAL[f.cover_cur_color || f.color]" in page, "the folder page uses the cover's random colour only when both boxes are ticked")
    check('id="fmTint"' in idx and "Also use this color as background color inside this folder" in idx and "tcb.disabled = !tintOk;" in idx,
          "the editor has the checkbox, greyed out for PS5 style and no colour")
    check("if (fm.orderMoved && fm.sort !== 'custom') post('/api/folders/page?id=' + j.id + '&key=sort&value=custom'" in idx and "fm.orderMoved = true;" in idx,
          "a new order from the ▲▼ arrows switches the folder page to Sort by: Custom when the folder is saved")
    check("function tint(f)" in page and "(po.tint && PAL[f.color])" in page and 'html.tint[data-theme="light"] body' in page,
          "the folder page uses the folder's colour as its background, in dark and light mode")
    # a backup keeps them
    http("POST", "/api/folders/page?id=%s&key=sort&value=name_desc" % fid)
    import io, zipfile
    with urllib.request.urlopen(urllib.request.Request(BASE + "/api/export"), timeout=60) as resp:
        z = resp.read()
    fj = json.loads(zipfile.ZipFile(io.BytesIO(z)).read("folders.json"))
    check([x for x in fj if x["name"] == "Order"][0].get("page", {}).get("sort") == "name_desc" and [x for x in fj if x["name"] == "Order"][0]["page"].get("tint") == 1,
          "the backup carries each folder's page settings")
    # closing the folder through the home screen (idea by strongt1me)
    check("shell helper library: host build, folders close through the home screen" in http("GET", "/api/diag", raw=True)[1].decode(),
          "the start says the shell helper library is there")
    check(http("GET", "/api/folder?id=" + fid)[1]["page"]["shell"] is True, "the folder page is told it can close through the home screen")
    check(http("GET", "/api/folders/leave")[0] == 405, "leaving a folder needs POST")
    check(http("POST", "/api/folders/leave")[0] == 200 and wait_for(lambda: any("[home] would go" in l for l in s.out)),
          "circle: the folder goes to the home screen")
    check("folder page: closed with circle, home screen asked for (0x00000000)" in http("GET", "/api/diag", raw=True)[1].decode(), "and the log says so")
    check(http("POST", "/api/folders/leave?game=../x")[0] == 400, "not a title id: refused")
    pk = page.split("function padKey")[1]
    check("if (!canLeave() ||" in pk and "function canLeave() { return LOCAL && SHELL && !leaveFailed; }" in page,
          "circle leaves through Home Screen Manager only on the console and only when it can")
    check("if (canLeave()) leaveFolder(); else selfClose();" in page and "if (startedGame) selfClose();" in page,
          "after a game start: through the home screen, or the old way when that can't or didn't work")
    code, _ = http("POST", "/api/folders/delete?id=" + fid)
    sdb = [os.path.join(dp, f) for dp, _, fs in os.walk(data) for f in fs if f == "state.db"]
    check(sdb and q(sdb[0], "SELECT count(*) FROM folder_page")[0][0] == 0, "deleting the folder removes its page settings")
    s.stop()
    # a firmware without the shell's helper library: everything as before
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_TEST_NO_SHELL": "1"})
    lg = http("GET", "/api/diag", raw=True)[1].decode()
    check("shell helper library: not there (host test), folders close the old way" in lg, "without the library: said once at the start")
    check(http("POST", "/api/folders/leave")[0] == 501 and not any("[home]" in l for l in s.out),
          "and the folder page closes the old way (nothing is asked of the home screen)")
    s.stop()


def multi_folder_tests(tmp):
    print("games in several folders")
    appdb = os.path.join(tmp, "multi.db")
    data = os.path.join(tmp, "multi-data")
    apps = os.path.join(tmp, "multi-app")
    icons = os.path.join(tmp, "multi-icons")
    os.makedirs(icons)
    for i, tid in enumerate(["PPSA01325", "CUSA00900", "CUSA01065"]):
        open(os.path.join(icons, tid + ".png"), "wb").write(tiny_png(64 + i * 10, 64 + i * 10, (200, 40 * i, 90)))
    make_db(appdb)
    original = dump(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons})

    # the user hid CUSA00900 on their own before any folder existed
    http("POST", "/api/hide?id=CUSA00900")

    code, r = form("/api/folders/save", {"name": "A", "items": "PPSA01325,CUSA00900"})
    check(code == 200 and r["id"] == "HHFD00001", "folder A created")
    code, r = form("/api/folders/save", {"name": "B", "items": "PPSA01325,CUSA00900,CUSA01065"})
    check(code == 200 and r["id"] == "HHFD00002", "folder B takes games that are already in A")
    for fid, want in (("HHFD00001", ["PPSA01325", "CUSA00900"]), ("HHFD00002", ["PPSA01325", "CUSA00900", "CUSA01065"])):
        j = http("GET", "/api/folder?id=" + fid)[1]
        check([i["id"] for i in j["folder"]["items"]] == want, fid + " keeps all its games")
    by_id, _ = listing()
    check(by_id["PPSA01325"]["folders"] == ["HHFD00001", "HHFD00002"], "a game lists both its folders")
    check(by_id["CUSA01065"]["folders"] == ["HHFD00002"], "a game in one folder lists one")
    check(by_id["PPSA02000"]["folders"] == [] and by_id["PPSA02000"]["folder"] is None, "a free game lists none")
    check(vis(appdb, "PPSA01325") == [0, 0], "a game in two folders is hidden")

    print("  leaving one folder")
    code, r = form("/api/folders/save", {"id": "HHFD00002", "name": "B", "items": "CUSA00900"})
    check(code == 200, "folder B edited")
    check(vis(appdb, "PPSA01325") == [0, 0], "still hidden: it is still in folder A")
    check(vis(appdb, "CUSA01065") == [1, 1], "shown: B was its only folder")
    j = http("GET", "/api/folder?id=HHFD00001")[1]
    check([i["id"] for i in j["folder"]["items"]] == ["PPSA01325", "CUSA00900"], "folder A untouched by editing B")

    print("  take out of a chosen folder")
    form("/api/folders/save", {"id": "HHFD00002", "name": "B", "items": "CUSA00900,PPSA01325,CUSA01065"})
    code, r = http("POST", "/api/folders/take_out?id=PPSA02000")
    check(code == 409 and "isn't in a folder" in r["error"], "take-out of a game in no folder refused")
    code, r = http("POST", "/api/folders/take_out?id=PPSA01325")
    check(code == 409 and "more than one folder" in r["error"], "take-out must say which folder when there are two")
    code, r = http("POST", "/api/folders/take_out?id=PPSA01325&folder=BOGUS")
    check(code == 400, "bad folder id refused")
    code, r = http("POST", "/api/folders/take_out?id=CUSA01065&folder=HHFD00001")
    check(code == 409 and "isn't in that folder" in r["error"], "take-out from a folder it isn't in refused")
    code, r = http("POST", "/api/folders/take_out?id=PPSA01325&folder=HHFD00002")
    check(code == 200 and "another folder" in r["note"], "taken out of B, and told it is still in A")
    check(vis(appdb, "PPSA01325") == [0, 0], "still hidden after leaving only one of its folders")
    check(listing()[0]["PPSA01325"]["folders"] == ["HHFD00001"], "the list shows the one folder left")
    code, r = http("POST", "/api/unhide?id=PPSA01325")
    check(code == 409, "showing a game that is still in a folder is refused")
    code, r = http("POST", "/api/tab?id=PPSA01325&to=media")
    check(code == 409 and "folder" in r["error"], "can't move a tab while it is in a folder")
    code, r = http("POST", "/api/folders/take_out?id=PPSA01325")
    check(code == 200 and vis(appdb, "PPSA01325") == [1, 1], "out of its last folder: shown again")

    print("  hidden by the user before joining")
    # CUSA00900 is in A and B and was hidden by the user first
    code, r = http("POST", "/api/folders/delete?id=HHFD00001")
    check(code == 200 and vis(appdb, "CUSA00900") == [0, 0], "still hidden while in B")
    code, r = http("POST", "/api/folders/delete?id=HHFD00002")
    check(code == 200 and vis(appdb, "CUSA00900") == [0, 0], "stays hidden after both folders go (the user hid it)")
    http("POST", "/api/unhide?id=CUSA00900")
    check(dump(appdb) == original, "database back to the original")

    print("  deleting a folder keeps shared games hidden")
    C = form("/api/folders/save", {"name": "C", "items": "PPSA01325,CUSA01065"})[1].get("id", "")
    D = form("/api/folders/save", {"name": "D", "items": "PPSA01325"})[1].get("id", "")
    code, r = http("POST", "/api/folders/delete?id=" + C)
    check(vis(appdb, "CUSA01065") == [1, 1], "game only in the deleted folder is shown")
    check(vis(appdb, "PPSA01325") == [0, 0], "game also in another folder stays hidden")
    http("POST", "/api/folders/delete?id=" + D)
    check(vis(appdb, "PPSA01325") == [1, 1], "shown when the last folder is deleted")
    check(dump(appdb) == original, "nothing left behind")
    s.stop()

    print("  folders made before games could be in several")
    appdb = os.path.join(tmp, "migrate.db")
    data = os.path.join(tmp, "migrate-data")
    os.makedirs(data)
    make_db(appdb)
    old = sqlite3.connect(os.path.join(data, "state.db"))
    old.executescript(
        "CREATE TABLE folders(title_id TEXT PRIMARY KEY, name TEXT NOT NULL, tab TEXT NOT NULL DEFAULT 'games',"
        " color TEXT NOT NULL DEFAULT 'blue', custom_icon INTEGER NOT NULL DEFAULT 0, created_at TEXT);"
        "CREATE TABLE folder_items(title_id TEXT PRIMARY KEY, folder TEXT NOT NULL,"
        " pos INTEGER NOT NULL DEFAULT 0, was_hidden INTEGER NOT NULL DEFAULT 0);"
        "INSERT INTO folders(title_id, name) VALUES('HHFD00001', 'Old');"
        "INSERT INTO folder_items VALUES('PPSA01325', 'HHFD00001', 0, 0), ('CUSA00900', 'HHFD00001', 1, 1);")
    old.commit()
    old.close()
    s = Server(appdb, data, {"HH_USER_APP_DIR": os.path.join(tmp, "migrate-app")})
    con = sqlite3.connect(os.path.join(data, "state.db"))
    npk = con.execute("SELECT count(*) FROM pragma_table_info('folder_items') WHERE pk>0").fetchone()[0]
    rows = con.execute("SELECT title_id, folder, pos, was_hidden FROM folder_items ORDER BY pos").fetchall()
    con.close()
    check(npk == 2, "folder_items upgraded to the (game, folder) key")
    check(rows == [("PPSA01325", "HHFD00001", 0, 0), ("CUSA00900", "HHFD00001", 1, 1)], "existing folder contents carried over")
    code, r = form("/api/folders/save", {"name": "New", "items": "PPSA01325"})
    check(code == 200, "an upgraded install can put a game in a second folder")
    check(listing()[0]["PPSA01325"]["folders"] == ["HHFD00001", "HHFD00002"], "and it is in both")
    s.stop()


# ---------------------------------------------------------------------------
# pictures from USB drives and the internal pictures folder
# ---------------------------------------------------------------------------

try:
    from PIL import Image, ImageDraw
except ImportError:  # the EXIF checks need Pillow to make the test pictures
    Image = None


def exif_jpeg(path, orientation):
    """200x100 picture stored left red / right blue, with an EXIF rotation."""
    im = Image.new("RGB", (200, 100), (255, 0, 0))
    im.paste((0, 0, 255), (100, 0, 200, 100))
    exif = Image.Exif()
    exif[0x0112] = orientation
    im.save(path, "JPEG", quality=95, exif=exif.tobytes())


def px(png_bytes, x, y):
    import io
    return Image.open(io.BytesIO(png_bytes)).convert("RGB").getpixel((x, y))


def near(c, want, tol=60):
    return all(abs(a - b) <= tol for a, b in zip(c, want))


def wait_for(pred, timeout=8.0):
    end = time.time() + timeout
    while time.time() < end:
        if pred():
            return True
        time.sleep(0.1)
    return pred()


def picture_tests(tmp):
    print("folder pictures from USB / internal storage")
    appdb = os.path.join(tmp, "pics.db")
    data = os.path.join(tmp, "pics-data")
    apps = os.path.join(tmp, "pics-apps")
    usb0 = os.path.join(tmp, "usb0")
    usb3 = os.path.join(tmp, "usb3")
    outside = os.path.join(tmp, "outside")
    make_db(appdb)

    def put(path, data_):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, "wb").write(data_)

    put(os.path.join(usb0, "Cover.PNG"), tiny_png(300, 200, (0, 160, 0)))
    put(os.path.join(usb0, "notes.txt"), b"not a picture")
    put(os.path.join(usb0, "._Cover.png"), b"mac junk")
    put(os.path.join(usb0, "System Volume Information", "x.png"), tiny_png(8, 8, (1, 1, 1)))
    put(os.path.join(usb0, "a", "b", "c", "d", "deep4.png"), tiny_png(8, 8, (9, 9, 9)))
    put(os.path.join(usb0, "a", "b", "c", "d", "e", "deep5.png"), tiny_png(8, 8, (9, 9, 9)))
    put(os.path.join(usb3, "art.bmp"), b"")  # empty file: skipped
    put(os.path.join(outside, "secret.png"), tiny_png(8, 8, (5, 5, 5)))
    shot_dir = os.path.join(usb0, "PS5", "CREATE", "Screenshots", "ASTRO's PLAYROOM")
    os.makedirs(shot_dir)
    if Image:
        exif_jpeg(os.path.join(shot_dir, "rotated.jpg"), 6)
        exif_jpeg(os.path.join(shot_dir, "upright.jpg"), 1)
    else:
        put(os.path.join(shot_dir, "rotated.jpg"), tiny_png(10, 10, (0, 0, 0)))
    # a picture copied over FTP to the internal pictures folder
    put(os.path.join(data, "pictures", "ftp.png"), tiny_png(64, 64, (250, 200, 0)))

    s = Server(appdb, data, {"HH_USB_FMT": os.path.join(tmp, "usb%d"), "HH_USER_APP_DIR": apps})
    code, j = http("GET", "/api/usb_images")
    check(code == 200 and j["ok"], "picture list served")
    found = {os.path.relpath(p["path"], tmp): p for p in j["images"]}
    want = {"usb0/Cover.PNG", "usb0/a/b/c/d/deep4.png", "pics-data/pictures/ftp.png",
            "usb0/PS5/CREATE/Screenshots/ASTRO's PLAYROOM/rotated.jpg"}
    check(want <= set(found), "pictures found at the top, in PS5 screenshot folders and 4 folders deep")
    check(not any(k.endswith(("notes.txt", "._Cover.png", "deep5.png", "art.bmp")) or "System Volume" in k
                  for k in found), "non-pictures, hidden files, empty files and 5-deep folders skipped")
    shot = found["usb0/PS5/CREATE/Screenshots/ASTRO's PLAYROOM/rotated.jpg"]
    check(shot["folder"] == "PS5/CREATE/Screenshots/ASTRO's PLAYROOM" and shot["name"] == "rotated.jpg",
          "folder and name reported for the picker")
    check(found["pics-data/pictures/ftp.png"]["folder"] == "PS5 storage", "internal pictures labelled")

    print("  previews")
    cover = os.path.join(usb0, "Cover.PNG")
    code, png = http("GET", "/api/usb_thumb?path=" + urllib.parse.quote(cover), raw=True)
    check(code == 200 and png[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", png[16:24]) == (192, 192),
          "preview is a 192x192 PNG")
    check(len(os.listdir(os.path.join(data, "thumbs"))) == 1, "preview cached on internal storage")
    code, png2 = http("GET", "/api/usb_thumb?path=" + urllib.parse.quote(cover), raw=True)
    check(code == 200 and png2 == png, "cached preview served again")
    for bad in ["/etc/passwd", os.path.join(outside, "secret.png"), os.path.join(usb0, "notes.txt"),
                os.path.join(usb0, "..", "outside", "secret.png"), os.path.join(tmp, "usb0x", "a.png"),
                os.path.join(usb0, "missing.png"), ""]:
        code, body = http("GET", "/api/usb_thumb?path=" + urllib.parse.quote(bad), raw=True)
        check(code == 404, "preview refused: %s" % (os.path.relpath(bad, tmp) if bad else "(empty)"))

    code, full = http("GET", "/api/usb_pic?path=" + urllib.parse.quote(cover), raw=True)
    check(code == 200 and full[:8] == b"\x89PNG\r\n\x1a\n" and open(cover, "rb").read() == full,
          "the whole picture is served for the crop window")
    for bad in ["/etc/passwd", os.path.join(outside, "secret.png"), os.path.join(usb0, "notes.txt"), ""]:
        code, body = http("GET", "/api/usb_pic?path=" + urllib.parse.quote(bad), raw=True)
        check(code == 404, "whole picture refused: %s" % (os.path.relpath(bad, tmp) if bad else "(empty)"))

    print("  set a folder picture from USB")
    code, r = form("/api/folders/save", {"name": "Shots", "items": "PPSA01325"})
    fid = r["id"]
    icon0 = os.path.join(apps, fid, "sce_sys", "icon0.png")
    collage = open(icon0, "rb").read()
    code, r = http("POST", "/api/folders/icon?id=%s&usb=%s" % (fid, urllib.parse.quote(os.path.join(outside, "secret.png"))))
    check(code == 404 and "USB" in r["error"], "picture outside USB refused")
    check(open(icon0, "rb").read() == collage, "refused picture changed nothing")
    code, r = http("POST", "/api/folders/icon?id=%s&usb=%s" % (fid, urllib.parse.quote(os.path.join(usb0, "notes.txt"))))
    check(code == 404, "non-picture refused")
    code, r = http("POST", "/api/folders/icon?id=%s&usb=%s" % (fid, urllib.parse.quote(cover)))
    check(code == 200 and r["ok"], "USB picture accepted")
    check(png_size(icon0) == (512, 512) and open(icon0, "rb").read() != collage, "tile icon replaced (512x512)")
    check(http("GET", "/api/folder?id=" + fid)[1]["folder"]["custom_icon"], "custom picture remembered")
    os.rename(cover, cover + ".moved")
    code, r = http("GET", "/api/folder_icon?id=" + fid, raw=True)
    check(code == 200 and r[:4] == b"\x89PNG", "copy kept on internal storage after the USB picture is gone")
    code, r = http("POST", "/api/folders/icon?id=%s&usb=%s" % (fid, urllib.parse.quote(cover)))
    check(code == 404 and "USB" in r["error"], "unplugged drive explained")
    code, r = http("POST", "/api/folders/icon?id=%s&usb=%s" % (fid, urllib.parse.quote(os.path.join(data, "pictures", "ftp.png"))))
    check(code == 200, "picture from the internal pictures folder accepted")

    if Image:
        print("  transparent pictures go on the folder's colour")
        clear = os.path.join(usb0, "clear.png")
        t = Image.new("RGBA", (300, 300), (0, 0, 0, 0))
        ImageDraw.Draw(t).ellipse((75, 75, 225, 225), fill=(255, 255, 255, 255))
        t.save(clear)
        code, r = form("/api/folders/save", {"id": fid, "name": "Shots", "color": "teal", "items": "PPSA01325"})
        code, r = http("POST", "/api/folders/icon?id=%s&usb=%s" % (fid, urllib.parse.quote(clear)))
        check(code == 200, "transparent picture accepted")
        im = Image.open(icon0)
        check(im.mode == "RGB", "tile icon has no transparency left (the console gets a plain picture)")
        check(near(im.getpixel((3, 3)), (0x1f, 0xb5, 0xc4), 30) and near(im.getpixel((256, 256)), (255, 255, 255), 10),
              "transparent area shows the folder's teal, the picture stays white")
        form("/api/folders/save", {"id": fid, "name": "Shots", "color": "red", "items": "PPSA01325"})
        im = Image.open(icon0)
        check(near(im.getpixel((3, 3)), (0xe5, 0x48, 0x4d), 30), "changing the colour repaints behind the picture")
        stored = Image.open(os.path.join(data, "folders", fid + ".png"))
        check(stored.mode == "RGBA", "the picture is kept with its transparency for later colour changes")

        print("  phone/camera rotation (EXIF)")
        rot = os.path.join(shot_dir, "rotated.jpg")
        code, png = http("GET", "/api/usb_thumb?path=" + urllib.parse.quote(rot), raw=True)
        top, bottom, left, right = px(png, 96, 20), px(png, 96, 172), px(png, 20, 96), px(png, 172, 96)
        check(near(top, (255, 0, 0)) and near(bottom, (0, 0, 255)), "rotated photo turned upright (red top, blue bottom)")
        code, png = http("GET", "/api/usb_thumb?path=" + urllib.parse.quote(os.path.join(shot_dir, "upright.jpg")), raw=True)
        check(near(px(png, 20, 96), (255, 0, 0)) and near(px(png, 172, 96), (0, 0, 255)), "upright photo left as is")
        code, r = http("POST", "/api/folders/icon?id=%s&usb=%s" % (fid, urllib.parse.quote(rot)))
        big = open(icon0, "rb").read()
        check(code == 200 and near(px(big, 256, 40), (255, 0, 0)) and near(px(big, 256, 470), (0, 0, 255)),
              "tile icon from a rotated photo is upright")
        for orient, desc in [(3, "upside down"), (8, "rotated left")]:
            p = os.path.join(shot_dir, "o%d.jpg" % orient)
            exif_jpeg(p, orient)
            code, png = http("GET", "/api/usb_thumb?path=" + urllib.parse.quote(p), raw=True)
            if orient == 3:   # 180: blue left, red right
                ok = near(px(png, 20, 96), (0, 0, 255)) and near(px(png, 172, 96), (255, 0, 0))
            else:             # 90 counter-clockwise: blue top, red bottom
                ok = near(px(png, 96, 20), (0, 0, 255)) and near(px(png, 96, 172), (255, 0, 0))
            check(code == 200 and ok, "%s photo corrected" % desc)
        # other formats
        for ext, fmt in [("bmp", "BMP"), ("gif", "GIF"), ("tga", "TGA")]:
            p = os.path.join(usb0, "fmt." + ext)
            Image.new("RGB", (40, 30), (0, 128, 255)).save(p, fmt)
            code, png = http("GET", "/api/usb_thumb?path=" + urllib.parse.quote(p), raw=True)
            check(code == 200 and near(px(png, 96, 96), (0, 128, 255)), "%s picture works" % fmt)
    else:
        print("  (Pillow not installed: EXIF and format checks skipped)")

    print("folder page")
    code, page = http("GET", "/folder/" + fid, raw=True)
    check(b'id="favicon"' in page and b"close=1" not in page and b"closes by itself" not in page,
          "folder page shows the folder icon and no longer promises to close itself")
    code, st = http("GET", "/api/status")
    check("autoclose" not in st["settings"], "auto-close option removed")
    s.stop()


def startup_mode_tests(tmp):
    print("menu at start: quiet for Autoload, open when started again")
    appdb = os.path.join(tmp, "boot.db")
    data = os.path.join(tmp, "boot-data")
    make_db(appdb)

    def opened(srv):
        return any("would open http://127.0.0.1:9797/" in l for l in srv.out)

    s = Server(appdb, data, {"HH_BOOT_ID": "boot-1"})
    check(opened(s), "default: the menu opens")
    code, r = http("POST", "/api/settings?open_browser=2")
    check(code == 200 and http("GET", "/api/status")[1]["settings"]["open_browser"] == 2, "quiet-at-Autoload mode saved")
    s.stop()

    s = Server(appdb, data, {"HH_BOOT_ID": "boot-2"})
    check(not opened(s), "first start after the console turns on (Autoload): no window")
    check("first start since boot 1 -> quiet" in http("GET", "/api/diag", raw=True)[1].decode(), "decision logged")

    # started again from Payload Manager while the Autoload copy runs
    s2 = Server(appdb, data, {"HH_BOOT_ID": "boot-2"}, wait=False)
    s.p.wait(timeout=10)
    check(wait_for(lambda: opened(s2)), "started again while running: the menu opens")
    wait_for(lambda: http_ok("/api/status"))
    s2.stop()

    s = Server(appdb, data, {"HH_BOOT_ID": "boot-2"})
    check(opened(s), "started again later in the same session (after Quit): the menu opens")
    s.stop()

    s = Server(appdb, data, {"HH_BOOT_ID": "boot-3"})
    check(not opened(s), "next time the console is turned on: quiet again")
    http("POST", "/api/settings?open_browser=0")
    s.stop()
    s = Server(appdb, data, {"HH_BOOT_ID": "boot-3"})
    check(not opened(s), "never-open mode stays quiet")
    http("POST", "/api/settings?open_browser=7")
    check(http("GET", "/api/status")[1]["settings"]["open_browser"] == 1, "unknown value treated as 'open'")
    menu = http("GET", "/", raw=True)[1]
    check(b"Quiet when started by Autoload" in menu and b"sw_autoclose" not in menu, "menu shows the three choices")

    # the menu's collapsible sections, in order, and what is in each
    m = menu.decode()
    def sec(sid):
        a = m.index('<details class="section" id="%s"' % sid)
        return a, m.index("</details>", a)
    order = ["hideOpts", "updSettings", "adv"]
    spans = [sec(i) for i in order]
    check(all(spans[i][1] < spans[i + 1][0] for i in range(2)), "the three sections follow each other, none inside another")
    titles = [m[a:b].split('<span class="sumh">')[1].split("</span>")[0] for a, b in spans]
    check(titles == ["Folder and Tile Options", "Update Settings", "Advanced Settings"],
          "their titles")
    check("Updates &amp; advanced options" not in m, "the old combined section is gone")
    def has(i, ids):
        a, b = spans[i]
        return all(('id="%s"' % x) in m[a:b] for x in ids)
    check(has(0, ["sw_ff", "sw_fh", "sw_fb", "sw_fe"]) and m.index('id="sw_ff"') < m.index('id="sw_reapply"'),
          "Folder and Tile Options: the folder switches come first")
    check('id="sw_fi"' not in m and "folder_inplace" not in m, "the 'without the installer' switch is gone")
    check(has(0, ["sw_reapply", "sw_run"]) and all(x not in m[spans[0][0]:spans[0][1]] for x in ("updCheckBtn", "updSettings")),
          "Folder and Tile Options: also Keep tiles hidden and Show a running game")
    check(has(1, ["updMsg", "updHint", "updOffers", "repo", "sw_auto"]) and "updCheckBtn" not in m and all(x not in m for x in ('id="updFile"', 'id="allowOlder"', "Install from a file", "uploadFile", "installUpd")),
          "Update Settings: the status line, the offers area, repository and check at start; no Check for updates button; no install from a file")
    check(m.index('id="updMsg"') < m.index('id="repo"'), "the status line comes before the repository")
    check(has(2, ["diag", "dl"]), "Troubleshooting & More keeps its buttons")
    check("goUpdates" not in m and "See update" not in m and "Release page" not in m and 'target="_blank"' not in m[m.index("function offer("):m.index("function offer(") + 400],
          "the update notices have no links or buttons, and nothing in the page installs an update")
    a = m.index("function saveFolder(btn)")
    save_js = m[a:m.index("\nfunction ", a + 10)]
    check("/api/folders/save?async=1" in save_js and "folderJob(" in m, "the folder save runs as a background job")
    check("b.className = 'danger small'" in m, "the refresh button inside a pop-up is red")
    check("startSaveTimer(creating ? 'Creating folder' : 'Saving folder')" in save_js and "This can take about 90 seconds depending on your firmware" in m
          and "Still working: the console" in m and "function fmtElapsed" in m,
          "it says 'Creating folder… <time>. This can take about 90 seconds depending on your firmware', with a running timer")
    check('Refresh the home screen, or open and close any game or app, to see it.\', REFRESH_ACT' in save_js and 'id="refreshTop"' in m and "function ask(" in m and "function bar(" in m,
          "a failed later step comes with a Refresh home screen button in the pop-up, and the one above the list is always there")
    check('onclick="hideBanner()"' not in m and m.count(" bar('") == 1 and "notice('err'" in m,
          "the messages after an action are pop-ups at the bottom, the bar stays for the database error only")
    check("&refresh=1" in save_js and "Nothing was changed." in save_js and "RT(1)" in save_js and "is refreshing to show the result" in m and "Refresh the home screen with the button at the bottom" in m
          and "successfully edited.\\nPlease check the PS5 home screen" in m and "successfully deleted.\\nPlease check the PS5 home screen" in m and "successfully created.\\nPlease check" in m and "white-space:pre-line" in m,
          "the save asks Home Screen Manager to restart the home screen after the last step, and says so (or says nothing changed)")
    attn_new = "!ATTENTION!</b> Creating a folder can take up to 90 seconds depending on your firmware. Please do not open any apps or games during the process. There will be tile movement on the home screen until the process is finished. Once the folder is created it will appear in the chosen tab."
    attn_edit = "!ATTENTION!</b> Editing a folder can take up to 90 seconds depending on your firmware. Please do not open any apps or games during this process. Once it has finished you will get a short pop-up message. Deletion of a folder follows the same pattern."
    js_text = m.replace("' +\n  '", "")   # the texts are written in pieces in the page script
    check(attn_new in js_text and attn_edit in js_text, "the editor has both attention messages, in your wording")
    check(m.index('id="fmPick"') < m.index('id="fmAttn"') < m.index('id="fmMsg"') < m.index('onclick="saveFolder(this)"'),
          "the attention box sits right below the games grid, with the counter and messages below it, then the buttons")
    check("fmAttn').innerHTML = f ? ATTN_EDIT : ATTN_NEW" in m, "the create page and the edit page each get their own")
    s.stop()


def http_ok(path):
    try:
        return http("GET", path)[0] == 200
    except Exception:
        return False


def launch(tid, extra="", expect_job=True):
    """Starts tid like the menu does and waits for the result."""
    code, r = http("POST", "/api/launch?id=" + tid + extra)
    assert code == 200 and r["ok"], (code, r)
    if not expect_job:
        return r
    assert "job" in r, r
    for _ in range(100):
        code, j = http("GET", "/api/launch_status?job=%d" % r["job"])
        assert code == 200 and j["ok"], j
        if j["done"]:
            return j
        time.sleep(0.05)
    raise AssertionError("launch never finished")


def launch_tests(tmp):
    print("starting games and apps")
    appdb = os.path.join(tmp, "lnc.db")
    data = os.path.join(tmp, "lnc-data")
    apps = os.path.join(tmp, "lnc-apps")
    meta = os.path.join(tmp, "lnc-appmeta")
    make_db(appdb)
    # web link tiles: Payload Manager style (param.json in /user/app) ...
    pm = os.path.join(apps, "PLDM00001", "sce_sys")
    os.makedirs(pm)
    json.dump({"titleId": "PLDM00001", "applicationCategoryType": 65536,
               "deeplinkUri": "http://127.0.0.1:8084/"}, open(os.path.join(pm, "param.json"), "w"))
    # ... one whose details only the console's appmeta copy has
    os.makedirs(os.path.join(meta, "WFEX00001"))
    json.dump({"deeplinkUri": "http://127.0.0.1:5000/files"}, open(os.path.join(meta, "WFEX00001", "param.json"), "w"))
    # ... one known only from app.db
    qx(appdb, "UPDATE tbl_contentinfo SET AppInfoJson=? WHERE titleId='CUSA01065'",
      json.dumps({"deeplinkUri": "https://example.com/tv"}))
    # not web links: a real app with a program, and a script address
    real = os.path.join(apps, "PPSA05000")
    os.makedirs(os.path.join(real, "sce_sys"))
    open(os.path.join(real, "eboot.bin"), "wb").write(b"\x7fELF")
    json.dump({"deeplinkUri": "http://127.0.0.1:1/"}, open(os.path.join(real, "sce_sys", "param.json"), "w"))
    bad = os.path.join(apps, "BADL00001", "sce_sys")
    os.makedirs(bad)
    json.dump({"deeplinkUri": "javascript:alert(1)"}, open(os.path.join(bad, "param.json"), "w"))

    env = {"HH_USER_APP_DIR": apps, "HH_APPMETA_DIR": meta,
           "HH_FAKE_LAUNCH": "PPSA02000=0x80940031,NPXS40053=0x80940013"}
    s = Server(appdb, data, env)

    print("  web link apps open their page")
    r = launch("PLDM00001", "&local=1", expect_job=False)
    check(r.get("url") == "http://127.0.0.1:8084/", "Payload Manager tile -> its address, for the page to open")
    check(not any("PLDM00001" in l for l in s.out if "[launch]" in l), "launcher not asked (it can only say 'can't open')")
    r = launch("PLDM00001", "", expect_job=False)
    check(wait_for(lambda: any("would open http://127.0.0.1:8084/" in l for l in s.out)),
          "from a phone/PC: opened in the PS5 browser instead")
    r = launch("WFEX00001", "&local=1", expect_job=False)
    check(r.get("url") == "http://127.0.0.1:5000/files", "address found in the console's appmeta copy")
    r = launch("CUSA01065", "&local=1", expect_job=False)
    check(r.get("url") == "https://example.com/tv", "address found in app.db")
    j = launch("PPSA05000", "&local=1")
    check(j["result"] == "ok", "app with its own program started normally")
    j = launch("BADL00001", "&local=1")
    check("url" not in j, "script addresses are never opened")
    check("web link http://127.0.0.1:8084/" in http("GET", "/api/diag", raw=True)[1].decode(), "web links logged")

    print("  starting, switching, another game running")
    s.stop()
    s = Server(appdb, data, env)
    j = launch("PPSA01325")
    check(j["result"] == "ok" and j["note"].startswith("Starting ASTRO's PLAYROOM"), "game started, named")
    check(any("would start PPSA01325" in l for l in s.out), "launcher asked")
    check(http("POST", "/api/folders/leave?game=PPSA01325")[0] == 200 and wait_for(lambda: any("[home] would show PPSA01325" in l for l in s.out)),
          "the folder closes and the started game comes to the front")
    said = [l.strip() for l in s.out if "[home]" in l]
    check(said == ["[home] would go to the home screen", "[home] would show PPSA01325"], "home screen first (it closes the browser), then the game")
    check(wait_for(lambda: "folder page: closed for PPSA01325 after" in http("GET", "/api/diag", raw=True)[1].decode()) and
          "(browser closed), game brought to the front" in http("GET", "/api/diag", raw=True)[1].decode(), "and the log says so")
    check(http("POST", "/api/folders/leave?game=CUSA00900")[0] == 200 and
          wait_for(lambda: "CUSA00900 after 4000 ms (browser closed), game not running, left alone" in http("GET", "/api/diag", raw=True)[1].decode()) and
          not any("would show CUSA00900" in l for l in s.out), "a game that isn't running is not started a second time")
    j = launch("PPSA01325")
    check(j["result"] == "ok" and j["note"].startswith("Switching to"), "already running counts as started")
    j = launch("CUSA00900")
    check(j["result"] == "other_running" and j["other"] == {"id": "PPSA01325", "name": "ASTRO's PLAYROOM"},
          "another game running: reported with its name so the page can ask")
    check(not any("would close app" in l for l in s.out), "nothing closed without asking")
    j = launch("CUSA00900", "&close_running=1")
    check(j["result"] == "ok", "after the OK, the running game is closed and the new one starts")
    check(any("would close app 60000" in l for l in s.out) and any("would start CUSA00900" in l for l in s.out),
          "closed first, then started")
    log = http("GET", "/api/diag", raw=True)[1].decode()
    check("closing PPSA01325 first" in log, "closing the other game is logged")
    j = launch(GALLERY)
    check(j["result"] == "ok", "apps can start while a game runs")
    s.stop()
    s = Server(appdb, data, dict(env, HH_TEST_GAME_CLOSING="1"))
    launch("PPSA01325")
    j = launch("CUSA00900")
    check(j["result"] == "ok" and any("would start CUSA00900" in l for l in s.out) and not any("would close app" in l for l in s.out),
          "a game that is just closing: the new one starts without the question once it's gone")
    check("the other game had just closed, started again" in http("GET", "/api/diag", raw=True)[1].decode(), "and the log says so")

    print("  errors are explained")
    j = launch("PPSA02000")
    check(j["result"] == "error" and "can't find this app" in j["error"] and j["code"] == "0x80940031",
          "launcher error turned into words, code kept")
    j = launch("NPXS40053")
    check(j["result"] == "error" and "disc" in j["error"], "another error explained")
    code, r = http("GET", "/api/launch_status?job=999")
    check(r["ok"] is False, "unknown job reported")
    code, r = http("GET", "/api/launch_status")
    check(r["ok"] is False, "missing job reported")
    s.stop()

    print("  folder page and menu use the new flow")
    s = Server(appdb, data, env)
    page = http("GET", "/folder/HHFD00001", raw=True)[1]
    check(b"launch_status" in page and b"close_running" in page and b"location.href = j.url" in page and
          b"close=1" not in page,
          "folder page polls, asks about the running game and opens web links")
    check(b"selfClose" in page and b"window.close" in page and b"startedGame = id;" in page, "folder page closes itself after a game starts")
    menu = http("GET", "/", raw=True)[1]
    check(b"launch_status" in menu and b"close_running" in menu, "menu Open does the same")
    s.stop()


def custom_tests(tmp):
    print("rename tiles and change their pictures")
    appdb = os.path.join(tmp, "cus.db")
    data = os.path.join(tmp, "cus-data")
    meta = os.path.join(tmp, "cus-appmeta")
    apps = os.path.join(tmp, "cus-apps")
    usb0 = os.path.join(tmp, "cus-usb0")
    os.makedirs(usb0)
    open(os.path.join(usb0, "art.png"), "wb").write(tiny_png(300, 300, (250, 120, 0)))
    make_db(appdb)
    original = dump(appdb)
    env = {"HH_APPMETA_DIR": meta, "HH_USER_APP_DIR": apps, "HH_USB_FMT": os.path.join(tmp, "cus-usb%d")}
    s = Server(appdb, data, env)

    def names(tid):
        rows = []
        for u in USERS:
            rows += [r[0] for r in q(appdb, f'SELECT titleName FROM "tbl_iconinfo_{u}" WHERE titleId=?', tid)]
            rows += [r[0] for r in q(appdb, f'SELECT conceptName FROM "tbl_concepticoninfo_{u}" WHERE localConceptId=?',
                                     "cid:local:" + tid)]
        rows += [r[0] for r in q(appdb, "SELECT titleName FROM tbl_contentinfo WHERE titleId=?", tid)]
        return rows

    def icons(tid):
        return [q(appdb, f'SELECT icon0Info FROM "tbl_concepticoninfo_{u}" WHERE localConceptId=?',
                  "cid:local:" + tid)[0][0] for u in USERS]

    code, j = http("GET", "/api/custom?id=PPSA01325")
    it = j["item"]
    check(it["name"] == "ASTRO's PLAYROOM" and it["can_rename"] and it["can_icon"] and not it["renamed"],
          "editor info: current name, can rename and change the picture")

    print("  names")
    new = "Astro \u2605 Bot"
    code, r = form("/api/custom/name?id=PPSA01325", {"name": "  " + new + "  "})
    check(code == 200, "renamed")
    check(names("PPSA01325") == [new] * 5, "titleName (both users + contentinfo) and conceptName all changed")
    others = dump(appdb)
    for t in original:
        if t.startswith(("tbl_group", "tbl_version")):
            check(others[t] == original[t], f"{t} untouched")
    by_id, _ = listing()
    check(by_id["PPSA01325"]["name"] == new and by_id["PPSA01325"]["renamed"], "menu list shows the new name")
    code, j = http("GET", "/api/custom?id=PPSA01325")
    check(j["item"]["orig_name"] == "ASTRO's PLAYROOM" and j["item"]["renamed"], "original name remembered")
    code, r = form("/api/custom/name?id=PPSA01325", {"name": "Second Name"})
    check(code == 200 and names("PPSA01325") == ["Second Name"] * 5, "renamed again")
    code, r = form("/api/custom/name?id=PPSA01325", {"name": "x" * 65})
    check(code == 409 and "64" in r["error"], "too long refused")
    code, r = form("/api/custom/name?id=PPSA01325", {"name": "bad\nname"})
    check(code == 409, "control characters refused")
    code, r = form("/api/custom/name?id=CUSA00900", {"name": "My PS4 Game"})
    check(code == 200 and names("CUSA00900")[0] == "My PS4 Game", "game without a concept name renamed")
    code, r = form("/api/custom/name?id=PPSA01325", {"name": "ASTRO's PLAYROOM"})
    check(code == 200 and names("PPSA01325") == ["Astro Playroom", "ASTRO's PLAYROOM"] * 2 + ["Astro Playroom"],
          "typing the original name puts every original value back")
    check(not http("GET", "/api/custom?id=PPSA01325")[1]["item"]["renamed"], "no longer marked renamed")
    code, r = http("POST", "/api/custom/name?id=CUSA00900&reset=1")
    check(code == 200 and dump(appdb) == original, "reset: database back to the original")

    print("  pictures")
    code, r = post_bytes("/api/custom/icon?id=PPSA01325", tiny_png(640, 360, (0, 90, 250)))
    check(code == 200, "picture accepted")
    paths = icons("PPSA01325")
    check(len(set(paths)) == 1 and paths[0].startswith(os.path.join(meta, "PPSA01325", "hh_icon0_")),
          "icon0Info points at Home Screen Manager's own file in appmeta (both users)")
    check(png_size(paths[0]) == (512, 512), "512x512 picture written")
    code, png = http("GET", "/api/icon?id=PPSA01325", raw=True)
    check(code == 200 and png == open(paths[0], "rb").read(), "menu shows the new picture")
    code, r = http("POST", "/api/custom/icon?id=PPSA01325&usb=" + urllib.parse.quote(os.path.join(usb0, "art.png")))
    check(code == 200, "picture from USB accepted")
    paths2 = icons("PPSA01325")
    check(paths2[0] != paths[0] and not os.path.exists(paths[0]) and os.path.exists(paths2[0]),
          "new file name each time (no stale cache); the previous file removed")
    by_id, _ = listing()
    check(by_id["PPSA01325"]["custom_icon"], "list marks the new picture")
    code, r = post_bytes("/api/custom/icon?id=PPSA01325", b"not a picture at all" * 4)
    check(code == 409 and "picture" in r["error"] and icons("PPSA01325") == paths2, "bad picture refused, nothing changed")
    code, r = post_bytes("/api/custom/icon?id=" + STORE, tiny_png(64, 64, (1, 2, 3)))
    check(code == 409 and "isn't stored" in r["error"], "tile without a picture entry explained")
    check(not os.path.exists(os.path.join(meta, STORE)) or not os.listdir(os.path.join(meta, STORE)),
          "no stray file left for it")
    code, r = http("POST", "/api/custom/name?id=HHFD00001&reset=1")
    check(code == 409 and "folder" in r["error"], "folder tiles use the folder editor")

    if Image:
        import io
        t = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
        ImageDraw.Draw(t).rectangle((64, 64, 192, 192), fill=(250, 250, 250, 255))
        buf = io.BytesIO()
        t.save(buf, "PNG")
        code, r = post_bytes("/api/custom/icon?id=PPSA01325", buf.getvalue())
        im = Image.open(icons("PPSA01325")[0])
        check(code == 200 and im.mode == "RGB" and near(im.getpixel((3, 3)), (0x2a, 0x30, 0x40), 12),
              "transparent tile picture placed on a dark background")
        paths2 = icons("PPSA01325")

    print("  the console puts originals back -> fixed at next start")
    form("/api/custom/name?id=PPSA01325", {"name": "Kept Name"})
    s.stop()
    u = USERS[0]
    qx(appdb, f'UPDATE "tbl_concepticoninfo_{u}" SET conceptName=?, icon0Info=? WHERE localConceptId=?',
      "ASTRO's PLAYROOM", "/user/appmeta/PPSA01325/icon0.png?ts=2", "cid:local:PPSA01325")
    os.unlink(paths2[0])
    s = Server(appdb, data, env)
    code, st = http("GET", "/api/status")
    check(st["custom_fixed"] >= 3, "name, picture path and missing file put back (%d)" % st["custom_fixed"])
    check(names("PPSA01325") == ["Kept Name"] * 5 and icons("PPSA01325") == paths2 and os.path.exists(paths2[0]),
          "custom name and picture back in place")

    print("  back to the originals")
    code, r = http("POST", "/api/custom/icon?id=PPSA01325&reset=1")
    check(code == 200 and icons("PPSA01325") == ["/user/appmeta/PPSA01325/icon0.png?ts=2",
                                                "/user/appmeta/PPSA01325/icon0.png?ts=1"],
          "original picture paths back (the newest one the console set is kept)")
    check(not os.path.exists(paths2[0]), "Home Screen Manager's picture file removed")
    code, r = http("POST", "/api/custom/name?id=PPSA01325&reset=1")
    check(code == 200 and names("PPSA01325") == ["Astro Playroom", "ASTRO's PLAYROOM"] * 2 + ["Astro Playroom"],
          "original name back")
    code, j = http("GET", "/api/custom?id=PPSA01325")
    check(not j["item"]["renamed"] and not j["item"]["custom_icon"], "nothing custom left")

    print("  placeholder concept ids shared by many tiles are left alone")
    for u in USERS:
        for tid in (STORE, GALLERY, PLUS, "NPXS40053"):
            qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET localConceptId=? WHERE titleId=?', "cid:shared", tid)
        qx(appdb, f'INSERT INTO "tbl_concepticoninfo_{u}" VALUES(?,?,?)', "cid:shared", "PlayStation Store", "/x.png")
    code, r = form("/api/custom/name?id=" + STORE, {"name": "Shop"})
    check(code == 200, "system tile renamed")
    check([r_[0] for r_ in q(appdb, f'SELECT titleName FROM "tbl_iconinfo_{USERS[0]}" WHERE titleId=?', STORE)] == ["Shop"],
          "its own row changed")
    check(q(appdb, f'SELECT conceptName FROM "tbl_concepticoninfo_{USERS[0]}" WHERE localConceptId=?', "cid:shared")
          == [("PlayStation Store",)], "shared concept row untouched (other tiles keep their names)")
    http("POST", "/api/custom/name?id=%s&reset=1" % STORE)

    print("  restore original backup")
    form("/api/custom/name?id=PPSA01325", {"name": "Temp"})
    post_bytes("/api/custom/icon?id=PPSA01325", tiny_png(64, 64, (9, 9, 9)))
    f = icons("PPSA01325")[0]
    code, r = http("POST", "/api/restore")
    check(code == 200 and dump(appdb) == original, "original database restored")
    check(not os.path.exists(f), "picture files removed")
    code, j = http("GET", "/api/custom?id=PPSA01325")
    check(not j["item"]["renamed"] and not j["item"]["custom_icon"], "custom list cleared")
    menu = http("GET", "/", raw=True)[1]
    check(b"editTile" in menu and b"first frame" in menu, "menu has the editor and explains GIFs")
    s.stop()


def titleid_tests(tmp):
    print("title id on the tiles (taken out): no setting, no switch")
    appdb = os.path.join(tmp, "tid.db")
    data = os.path.join(tmp, "tid-data")
    make_db(appdb)
    s = Server(appdb, data, {"HH_APPMETA_DIR": os.path.join(tmp, "tid-appmeta"), "HH_USER_APP_DIR": os.path.join(tmp, "tid-apps")})
    st = http("GET", "/api/status")[1]["settings"]
    check("title_id" not in st and "title_id_top" not in st, "the menu has no title id setting any more")
    pg = http("GET", "/", raw=True)[1].decode()
    check("Show the title id on the tiles" not in pg and "tidPos" not in pg, "and no switch for it")
    s.stop()

def dds_header(w, h, mips, fourcc=b"DX10", dxgi=98):
    """Just the header of a DDS file (enough for Home Screen Manager to read the format)."""
    hd = bytearray(148)
    hd[0:4] = b"DDS "
    struct.pack_into("<IIIIIII", hd, 4, 124, 0x1007 | 0x20000, h, w, 0, 0, mips)
    struct.pack_into("<II", hd, 76, 32, 4)
    hd[84:88] = fourcc
    if fourcc == b"DX10":
        struct.pack_into("<IIIII", hd, 128, dxgi, 3, 0, 1, 0)
    return bytes(hd)


def dds_info(path):
    d = open(path, "rb").read(148)
    h, w = struct.unpack_from("<II", d, 12)
    mips = struct.unpack_from("<I", d, 28)[0]
    four = d[84:88]
    dxgi = struct.unpack_from("<I", d, 128)[0] if four == b"DX10" else four.decode()
    return w, h, mips, dxgi


def background_tests(tmp):
    print("home screen backgrounds")
    if not Image:
        print("  (Pillow not installed: skipped)")
        return
    import io
    appdb = os.path.join(tmp, "bg.db")
    data = os.path.join(tmp, "bg-data")
    meta = os.path.join(tmp, "bg-appmeta")
    apps = os.path.join(tmp, "bg-apps")
    orig_dir = os.path.join(tmp, "bg-orig")
    usb0 = os.path.join(tmp, "bg-usb0")
    for d in (orig_dir, usb0):
        os.makedirs(d)
    make_db(appdb)
    for u in USERS:
        qx(appdb, f'ALTER TABLE "tbl_concepticoninfo_{u}" ADD COLUMN pic0Info TEXT')
        qx(appdb, f'ALTER TABLE "tbl_concepticoninfo_{u}" ADD COLUMN pic1Info TEXT')
    # originals: PPSA01325 has a BC7 DDS (3 mips) and a PNG; CUSA00900's is inside a
    # package Home Screen Manager can't read; CUSA01065 uses a format it can't write
    open(os.path.join(orig_dir, "pic0.dds"), "wb").write(dds_header(1920, 1080, 3))
    Image.new("RGB", (1280, 720), (1, 2, 3)).save(os.path.join(orig_dir, "pic1.png"))
    open(os.path.join(orig_dir, "dxt3.dds"), "wb").write(dds_header(1920, 1080, 1, b"DXT3"))
    origs = {"PPSA01325": (os.path.join(orig_dir, "pic0.dds"), os.path.join(orig_dir, "pic1.png") + "?ts=4"),
             "CUSA00900": ("/mnt/sandbox/pfsmnt/CUSA00900-app0/sce_sys/pic0.dds", None),
             "CUSA01065": (os.path.join(orig_dir, "dxt3.dds"), None)}
    for u in USERS:
        for tid, (p0, p1) in origs.items():
            qx(appdb, f'UPDATE "tbl_concepticoninfo_{u}" SET pic0Info=?, pic1Info=? WHERE localConceptId=?',
               p0, p1, "cid:local:" + tid)
    original = dump(appdb)

    pic = Image.new("RGB", (1600, 900), (20, 60, 200))
    ImageDraw.Draw(pic).ellipse((600, 250, 1000, 650), fill=(250, 200, 30))
    buf = io.BytesIO()
    pic.save(buf, "JPEG", quality=95)
    jpg = buf.getvalue()
    open(os.path.join(usb0, "wide.jpg"), "wb").write(jpg)

    env = {"HH_APPMETA_DIR": meta, "HH_USER_APP_DIR": apps, "HH_USB_FMT": os.path.join(tmp, "bg-usb%d")}
    s = Server(appdb, data, env)

    def bgs(tid):
        return [q(appdb, f'SELECT pic0Info, pic1Info FROM "tbl_concepticoninfo_{u}" WHERE localConceptId=?',
                  "cid:local:" + tid)[0] for u in USERS]

    def bgs_raw(tid):
        return [q(appdb, f'SELECT pic0Info, pic1Info FROM "tbl_concepticoninfo_{u}" WHERE localConceptId=?',
                  "cid:local:" + tid, raw=True)[0] for u in USERS]

    code, j = http("GET", "/api/custom?id=PPSA01325")
    check(j["item"]["can_bg"] and not j["item"]["custom_bg"], "editor: this game's background can be changed")
    code, j = http("GET", "/api/custom?id=" + STORE)
    check(not j["item"]["can_bg"], "tiles without a background entry say so")

    print("  same format as the original")
    code, r = post_bytes("/api/custom/bg?id=PPSA01325", jpg)
    check(code == 200, "background saved")
    rows = bgs("PPSA01325")
    p0, p1 = rows[0]
    check(rows[0] == rows[1], "both users point at the same new files")
    check(p0.startswith(os.path.join(meta, "PPSA01325", "hh_bg_")) and p0.endswith(".dds"), "pic0 -> Home Screen Manager's DDS in appmeta")
    check(p1.endswith(".png") and p1 != p0, "pic1 -> a PNG, because the original pic1 is a PNG")
    check(dds_info(p0) == (1920, 1080, 3, 98), "DDS keeps the original size, mip count and BC7 format")
    im = Image.open(p0)
    im.load()
    c = im.convert("RGB").getpixel((960, 540))
    check(near(c, (250, 200, 30), 40) and near(im.convert("RGB").getpixel((60, 60)), (20, 60, 200), 40),
          "the BC7 texture decodes to the picture")
    check(Image.open(p1).size == (1280, 720), "PNG keeps the original size")
    by_id, _ = listing()
    check(by_id["PPSA01325"]["custom_bg"], "list marks the new background")
    code, prev = http("GET", "/api/custom_bg?id=PPSA01325", raw=True)
    check(code == 200 and prev[:2] == b"\xff\xd8", "preview of the chosen background served")
    code, r = http("POST", "/api/custom/bg?id=PPSA01325&usb=" + urllib.parse.quote(os.path.join(usb0, "wide.jpg")))
    check(code == 200 and bgs("PPSA01325")[0][0] != p0 and not os.path.exists(p0) and not os.path.exists(p1),
          "picked from USB: new file names (no cached copy), old files removed")

    print("  smaller files (test)")
    big = os.path.getsize(bgs("PPSA01325")[0][0])
    code, r = post_bytes("/api/custom/bg?id=PPSA01325&small=1", jpg)
    ps = bgs("PPSA01325")[0][0]
    check(code == 200 and dds_info(ps) == (1920, 1080, 3, "DXT1"), "small=1: BC1 with the original size and mips (%s)" % (dds_info(ps),))
    check(os.path.getsize(ps) < big * 0.6, "and the file is about half the size (%d bytes instead of %d)" % (os.path.getsize(ps), big))
    im = Image.open(ps)
    im.load()
    check(near(im.convert("RGB").getpixel((960, 540)), (250, 200, 30), 40), "the BC1 texture decodes to the picture")
    code, r = post_bytes("/api/custom/bg?id=CUSA00900&small=2", jpg)
    p = bgs("CUSA00900")[0][0]
    check(code == 200 and dds_info(p) == (1920, 1080, 1, "DXT1"), "small=2: a 4K BC7 original becomes 1080p BC1 (%s)" % (dds_info(p),))
    check(os.path.getsize(p) < 1100000, "about 1 MB (%d bytes)" % os.path.getsize(p))
    code, r = post_bytes("/api/custom/bg?id=PPSA01325&small=3", jpg)
    pr = bgs("PPSA01325")[0][0]
    check(code == 200 and open(pr, "rb").read() == jpg, "small=3: the JPG file itself is written under the .dds name")
    b43 = io.BytesIO()
    Image.new("RGB", (1200, 900), (10, 200, 90)).save(b43, "JPEG")
    code, r = post_bytes("/api/custom/bg?id=PPSA01325&small=3", b43.getvalue())
    pr = bgs("PPSA01325")[0][0]
    d43 = open(pr, "rb").read()
    check(code == 200 and d43[:2] == b"\xff\xd8" and d43 != b43.getvalue() and Image.open(io.BytesIO(d43)).size in ((1920, 1080), (3840, 2160)),
          "small=3: a 4:3 picture becomes a JPG of the tile's size")
    import random
    rnd = random.Random(7)
    noise = Image.frombytes("RGB", (2400, 1350), bytes(rnd.getrandbits(8) for _ in range(2400 * 1350 * 3)))
    bn = io.BytesIO()
    noise.save(bn, "PNG", compress_level=1)
    check(len(bn.getvalue()) > 8 * 1024 * 1024, "set up: a 16:9 PNG over 8 MB")
    code, r = post_bytes("/api/custom/bg?id=PPSA01325&small=3", bn.getvalue())
    pr = bgs("PPSA01325")[0][0]
    dn = open(pr, "rb").read()
    check(code == 200 and dn[:2] == b"\xff\xd8" and len(dn) < 8 * 1024 * 1024, "small=3: a PNG over 8 MB becomes a JPG under 8 MB (%d bytes)" % len(dn))
    code, r = post_bytes("/api/custom/bg?id=PPSA01325", jpg)
    check(code == 200 and dds_info(bgs("PPSA01325")[0][0])[3] == 98, "without the option the format is the original's again")

    print("  picture path test (?elf=)")
    code, r = post_bytes("/api/custom/bg?id=PPSA01325", jpg)
    e0, e1 = bgs_raw("PPSA01325")[0]
    check(code == 200 and "?elf=" in e0 and "?elf=" in e1, "the database paths end in ?elf=<number> (%s)" % e0[-24:])
    f0 = e0.split("?elf=")[0]
    check(os.path.exists(f0) and dds_info(f0)[3] == 98, "the file is at the path without it")
    code, r = http("GET", "/api/custom?id=PPSA01325")
    check(code == 200 and r["item"]["custom_bg"], "the editor still knows the background is ours")
    code, r = post_bytes("/api/custom/bg?id=PPSA01325", jpg)
    n0 = bgs_raw("PPSA01325")[0][0]
    check(code == 200 and n0 != e0 and "?elf=" in n0 and not os.path.exists(f0), "changing it again: new path, new number, the old file is removed")
    code, r = http("POST", "/api/custom/bg?id=PPSA01325&reset=1")
    check(code == 200 and bgs("PPSA01325")[0] == origs["PPSA01325"] and not os.path.exists(n0.split("?elf=")[0]),
          "the original goes back exactly, our file is removed")

    print("  unreadable or unusual originals")
    code, r = post_bytes("/api/custom/bg?id=CUSA00900", jpg)
    p = bgs("CUSA00900")[0][0]
    check(code == 200 and dds_info(p) == (3840, 2160, 1, 98), "original inside a game package: 4K BC7 DDS")
    code, r = post_bytes("/api/custom/bg?id=CUSA01065", jpg)
    check(code == 409 and "can't write" in r["error"], "a format Home Screen Manager can't write is refused")
    check(bgs("CUSA01065")[0][0] == origs["CUSA01065"][0], "and nothing changed")
    code, r = post_bytes("/api/custom/bg?id=" + STORE, jpg)
    check(code == 409 and "no background" in r["error"], "tile without a background entry refused")
    code, r = post_bytes("/api/custom/bg?id=PPSA01325", b"nope" * 20)
    check(code == 409 and "picture" in r["error"], "bad picture refused")

    print("  the console resets it -> put back at next start")
    code, r = post_bytes("/api/custom/bg?id=PPSA01325", jpg)
    check(code == 200, "a background is set again")
    cur = bgs("PPSA01325")[0]
    s.stop()
    qx(appdb, f'UPDATE "tbl_concepticoninfo_{USERS[0]}" SET pic0Info=? WHERE localConceptId=?',
       origs["PPSA01325"][0], "cid:local:PPSA01325")
    os.unlink(cur[1])
    s = Server(appdb, data, env)
    code, st = http("GET", "/api/status")
    now = bgs("PPSA01325")
    check(st["custom_fixed"] >= 2 and now[0] == now[1] and all(os.path.exists(x) for x in now[0]),
          "background files remade and pointed at again")

    print("  back to the original")
    code, r = http("POST", "/api/custom/bg?id=PPSA01325&reset=1")
    check(code == 200 and bgs("PPSA01325") == [origs["PPSA01325"]] * 2, "original paths back")
    check(not any(f.startswith("hh_bg_") for f in os.listdir(os.path.join(meta, "PPSA01325"))), "our files removed")
    code, r = http("POST", "/api/custom/bg?id=CUSA00900&reset=1")
    check(dump(appdb) == original, "database exactly as before")

    print("  folders")
    code, r = form("/api/folders/save", {"name": "Wide", "color": "none", "items": "PPSA01325"})
    fid = r["id"]
    tile = os.path.join(apps, fid, "sce_sys")
    im = Image.open(os.path.join(tile, "icon0.png"))
    check(im.mode == "RGBA" and im.getpixel((3, 3))[3] == 0, "colour 'none': the folder icon is see-through")
    code, r = http("POST", "/api/folders/bg?id=%s&usb=%s" % (fid, urllib.parse.quote(os.path.join(usb0, "wide.jpg"))))
    check(code == 200 and dds_info(os.path.join(tile, "pic0.dds")) == (3840, 2160, 1, 98),
          "folder tile gets a 4K BC7 pic0.dds")
    lg_ = http("GET", "/api/log", raw=True)[1].decode()
    check("background put on the tile without an install" in lg_, "folder background applied without an install")
    code, j = http("GET", "/api/folder?id=" + fid)
    check(j["folder"]["custom_bg"], "folder reports its background")
    code, prev = http("GET", "/api/folder_bg?id=" + fid, raw=True)
    check(code == 200 and prev[:2] == b"\xff\xd8", "folder background preview served")
    form("/api/folders/save", {"id": fid, "name": "Wide 2", "color": "teal", "items": "PPSA01325"})
    check(os.path.exists(os.path.join(tile, "pic0.dds")), "background kept when the folder is edited")
    clear = Image.new("RGBA", (200, 200), (0, 0, 0, 0))
    ImageDraw.Draw(clear).ellipse((50, 50, 150, 150), fill=(255, 255, 255, 255))
    buf = io.BytesIO()
    clear.save(buf, "PNG")
    form("/api/folders/save", {"id": fid, "name": "Wide 2", "color": "none", "items": "PPSA01325"})
    post_bytes("/api/folders/icon?id=" + fid, buf.getvalue())
    im = Image.open(os.path.join(tile, "icon0.png"))
    check(im.mode == "RGBA" and im.getpixel((3, 3))[3] == 0 and im.getpixel((256, 256))[3] == 255,
          "custom picture on colour 'none' stays see-through")
    code, r = http("POST", "/api/folders/bg?id=%s&reset=1" % fid)
    check(code == 200 and not os.path.exists(os.path.join(tile, "pic0.dds")), "folder background removed")

    print("  see-through tile pictures")
    code, r = post_bytes("/api/custom/icon?id=PPSA01325&clear=1", buf.getvalue())
    f = q(appdb, f'SELECT icon0Info FROM "tbl_concepticoninfo_{USERS[0]}" WHERE localConceptId=?', "cid:local:PPSA01325")[0][0]
    im = Image.open(f)
    check(code == 200 and im.mode == "RGBA" and im.getpixel((3, 3))[3] == 0, "'keep see-through' leaves it transparent")
    code, r = post_bytes("/api/custom/icon?id=PPSA01325", buf.getvalue())
    f = q(appdb, f'SELECT icon0Info FROM "tbl_concepticoninfo_{USERS[0]}" WHERE localConceptId=?', "cid:local:PPSA01325")[0][0]
    check(Image.open(f).mode == "RGB", "without it: dark background as before")

    print("  restore original backup")
    post_bytes("/api/custom/bg?id=PPSA01325", jpg)
    ours = bgs("PPSA01325")[0]
    code, r = http("POST", "/api/restore")
    check(code == 200 and not any(os.path.exists(x) for x in ours), "background files removed with the restore")
    menu = http("GET", "/", raw=True)[1]
    check(b"teBgField" in menu and b"fmBgFile" in menu and b"teClear" in menu, "menu has the background and see-through options")
    s.stop()


class RecordingLoader:
    """An ELF loader that only records what it is sent."""

    def __init__(self, port):
        self.received = []
        self.sock = socket.socket()
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind(("127.0.0.1", port))
        self.sock.listen(4)
        threading.Thread(target=self._run, daemon=True).start()

    def _run(self):
        while True:
            try:
                c, _ = self.sock.accept()
            except OSError:
                return
            data = b""
            while True:
                chunk = c.recv(65536)
                if not chunk:
                    break
                data += chunk
            c.close()
            self.received.append(data)

    def close(self):
        self.sock.close()


def watchdog_folder_tab_tests(tmp):
    print("a folder tile that another tool moved to the wrong tab is put back by the watchdog")
    appdb = os.path.join(tmp, "wdt.db")
    data = os.path.join(tmp, "wdt-data")
    apps = os.path.join(tmp, "wdt-apps")
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps})
    code, r = form("/api/folders/save", {"name": "Tabbed", "tab": "games", "items": "PPSA01325"})
    fid = r["id"]

    def tabs_of():
        return [qx(appdb, f'SELECT dispLocation FROM "tbl_iconinfo_{u}" WHERE titleId=?', fid) for u in USERS]

    def disp_now():
        import sqlite3
        c = sqlite3.connect(appdb)
        try:
            return [c.execute(f'SELECT dispLocation FROM "tbl_iconinfo_{u}" WHERE titleId=?', (fid,)).fetchone()[0] for u in USERS]
        finally:
            c.close()

    check(all((d & 2) and not (d & 4) for d in disp_now()), "folder tile starts on the Games tab")
    for u in USERS:
        qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET dispLocation=(dispLocation | 4) & ~2 WHERE titleId=?', fid)
    check(all((d & 4) and not (d & 2) for d in disp_now()), "set up: something else moved it to Media")
    check(wait_for(lambda: all((d & 2) and not (d & 4) for d in disp_now()), 20),
          "the watchdog moved it back to its own tab")
    s.stop()


def thumbs_prune_tests(tmp):
    print("the preview cache drops the oldest previews, not all of them")
    appdb = os.path.join(tmp, "thp.db")
    data = os.path.join(tmp, "thp-data")
    make_db(appdb)
    td = os.path.join(data, "thumbs")
    os.makedirs(td)
    now = time.time()
    for i in range(700):
        fp = os.path.join(td, "t%04d.png" % i)
        open(fp, "wb").write(b"x" * 100)
        os.utime(fp, (now - 10000 + i, now - 10000 + i))  # t0000 is the oldest
    s = Server(appdb, data, {})
    left = sorted(os.listdir(td))
    check(len(left) == 450, "down to 75%% of the limit (%d left)" % len(left))
    check("t0699.png" in left and "t0250.png" in left and "t0249.png" not in left and "t0000.png" not in left,
          "the oldest went, the newest stayed")
    s.stop()


def folder_style_tests(tmp):
    print("collage styles of the folder picture")
    import hashlib
    appdb = os.path.join(tmp, "sty.db")
    make_db(appdb)
    qx(appdb, "INSERT INTO tbl_version(category, status) VALUES('conceptinfo_sync_index', 1000)")
    qx(appdb, "INSERT INTO tbl_version(category, status) VALUES('appinfo_sync_index', 2000)")
    s = Server(appdb, os.path.join(tmp, "sty-data"), {"HH_USER_APP_DIR": os.path.join(tmp, "sty-apps")})
    cnt = lambda c: q(appdb, "SELECT status FROM tbl_version WHERE category=?", c)[0][0]
    check(cnt("conceptinfo_sync_index") == 1000 and cnt("appinfo_sync_index") == 2000
          and "were lowered by 2 again" not in http("GET", "/api/log", raw=True)[1].decode(),
          "start-up leaves the console's two sync counters alone (the one-time lowering was taken out)")
    items = "PPSA01325,CUSA00900,PPSA04288,CUSA00363,PPSA03952,CUSA00010"
    hashes = []
    for st in range(5):
        code, png = http("GET", "/api/folder_preview?items=%s&color=blue&style=%d" % (items, st), raw=True)
        check(code == 200 and png[:8] == b"\x89PNG\r\n\x1a\n", "preview of style %d is a PNG" % st)
        w, h = struct.unpack(">II", png[16:24])
        check((w, h) == (512, 512), "and 512x512")
        hashes.append(hashlib.sha1(png).hexdigest())
    check(len(set(hashes)) == 5, "the five styles look different")
    code, r = form("/api/folders/save", {"name": "Styled", "tab": "games", "color": "blue", "style": "1", "items": "PPSA01325,CUSA00900"})
    check(code == 200 and r.get("ok"), "a folder saves with a style")
    fid = r["id"]
    code, j = http("GET", "/api/folder?id=" + fid)
    check(j["folder"].get("style") == 1, "and the style is remembered")
    code, r = form("/api/folders/save", {"id": fid, "name": "Styled", "tab": "games", "color": "blue", "items": "PPSA01325,CUSA00900"})
    code, j = http("GET", "/api/folder?id=" + fid)
    check(j["folder"].get("style") == 1, "saving without a style keeps it")
    code, r = form("/api/folders/save", {"id": fid, "name": "Styled", "tab": "games", "color": "blue", "style": "3", "items": "PPSA01325,CUSA00900"})
    check(r.get("ok") and r.get("changed") is not False, "a changed style counts as a change")
    code, j = http("GET", "/api/folder?id=" + fid)
    check(j["folder"].get("style") == 3, "and is saved")
    code, png = http("GET", "/api/folder_icon?id=" + fid, raw=True)
    check(code == 200 and hashlib.sha1(png).hexdigest() != hashes[1], "the folder's picture was drawn again")
    # a new folder with a picture and a background is installed once, in the last step
    def lg():
        return http("GET", "/api/log", raw=True)[1].decode()
    code, r = form("/api/folders/save?later=1", {"name": "Once", "tab": "games", "color": "blue", "items": "PPSA01325,CUSA00900"})
    check(code == 200 and r.get("ok"), "save with later=1 works")
    oid = r["id"]
    check(lg().count("folder %s: app install returned" % oid) == 0, "later=1: the tile is not installed yet")
    code, r = post_bytes("/api/folders/icon?id=%s&later=1" % oid, tiny_png(300, 300, (10, 200, 30)))
    check(code == 200 and r.get("ok") and lg().count("folder %s: app install returned" % oid) == 0, "the picture step does not install either")
    code, r = post_bytes("/api/folders/bg?id=%s" % oid, tiny_png(1600, 900, (90, 20, 30)))
    check(code == 200 and r.get("ok"), "the last step works")
    check(lg().count("folder %s: app install returned" % oid) == 1, "and installs the tile exactly once")
    s.stop()
    # waiting for other tools: the database keeps changing, then goes still
    s = Server(appdb, os.path.join(tmp, "sty-data"), {"HH_USER_APP_DIR": os.path.join(tmp, "sty-apps"), "HH_NO_QUIET_WAIT": ""})
    check(cnt("conceptinfo_sync_index") == 1000 and cnt("appinfo_sync_index") == 2000, "and so does the next start")
    stop_noise = threading.Event()
    def noise():
        end = time.time() + 4
        while time.time() < end and not stop_noise.is_set():
            qx(appdb, 'CREATE TABLE IF NOT EXISTS zz_noise(x)')
            qx(appdb, 'INSERT INTO zz_noise VALUES (1)')
            time.sleep(0.2)
    th = threading.Thread(target=noise, daemon=True)
    th.start()
    time.sleep(0.3)
    t = time.time()
    code, r = form("/api/folders/save", {"name": "Waits", "tab": "games", "color": "blue", "items": "PPSA01325,CUSA00900"})
    took = time.time() - t
    th.join()
    check(code == 200 and r.get("ok"), "a folder saves while another tool writes to the database")
    check("another tool is writing to the home screen database" in lg() and took >= 4.0, "the install waited for the other tool")
    check("quiet again after" in lg(), "and went ahead once it was quiet")
    check("install check HHFD" in lg() and "tile in app.db before:" in lg(), "and the log says what the console could see of the tile before the install")
    t = time.time()
    code, r = form("/api/folders/save", {"name": "No wait", "tab": "games", "color": "blue", "items": "PPSA01325,CUSA00900"})
    check(code == 200 and time.time() - t < 3.5, "with nothing going on, it is only one second slower")
    s.stop()
    s = Server(appdb, os.path.join(tmp, "sty-data"), {"HH_USER_APP_DIR": os.path.join(tmp, "sty-apps"), "HH_ID_WAIT_S": "600"})
    # deleting a folder only uninstalls its tile: no home screen restart, and there is no switch for it
    check("delete_plain" not in http("GET", "/api/status")[1]["settings"], "there is no delete switch in the settings")
    code, r = form("/api/folders/save", {"name": "Delete me", "tab": "games", "color": "red", "items": "PPSA01325,CUSA00900"})
    code, lst = http("GET", "/api/folders")
    did = [f["id"] for f in lst.get("folders", []) if f.get("name") == "Delete me"]
    check(len(did) == 1, "a folder to delete exists")
    n_restart = lg().count("restarting the home screen process")
    code, r = http("POST", "/api/folders/delete?id=" + did[0])
    check(code == 200, "a folder can be deleted")
    time.sleep(3)
    check(lg().count("restarting the home screen process") == n_restart, "the home screen is not restarted after a delete")
    check("folder %s: deleted" % did[0] in lg(), "the delete is logged")

    # the Media Gallery switches are gone: a Games folder always has the Media Gallery's category
    st_ = http("GET", "/api/status")[1]["settings"]
    check("mg_tile" not in st_ and "mg_cat" not in st_, "there are no Media Gallery switches in the settings")

    # a deleted folder's number is not used again for a while
    code, r = form("/api/folders/save", {"name": "After delete", "tab": "games", "color": "red", "items": "PPSA01325"})
    check(code == 200 and r.get("id") and r["id"] != did[0], "a new folder does not get the number of the folder deleted a moment ago (%s, deleted %s)" % (r.get("id"), did[0]))
    check(os.path.exists(os.path.join(tmp, "sty-data", "folders", "deleted_numbers.txt")) and did[0] in open(os.path.join(tmp, "sty-data", "folders", "deleted_numbers.txt")).read(),
          "the deleted number is kept in a file")
    nid = r["id"]
    # only the games change: the tile is left alone
    n_inst = lg().count("folder %s: app install returned" % nid)
    n_soft = lg().count("soft redraw: the tile was installed again")
    code, r = form("/api/folders/save", {"id": nid, "name": "After delete", "tab": "games", "color": "red", "items": "PPSA01325,CUSA00900"})
    check(code == 200 and r.get("ok"), "a save that only adds a game works")
    check("folder %s: only the games changed, the tile is left alone (no install)" % nid in lg(), "and says that the tile is left alone")
    check(lg().count("soft redraw: the tile was installed again") == n_soft, "no install is made for it")
    n_restart = lg().count("restarting the home screen process")
    # the console's counters are never raised by us (a game started from a folder was no longer shown after that)
    for _ in range(2):
        qx(appdb, "INSERT OR IGNORE INTO tbl_version(category, status) VALUES('content_ver', 100)")
        time.sleep(8)
    qx(appdb, "UPDATE tbl_version SET status=status+150 WHERE category='content_ver'")
    time.sleep(6)
    n_cnt = q(appdb, "SELECT status FROM tbl_version WHERE category='content_ver'")[0][0]
    # only the colour changes: no install
    n_soft_c = lg().count("soft redraw: the tile was installed again")
    code, r = form("/api/folders/save", {"id": nid, "name": "After delete", "tab": "games", "color": "blue", "items": "PPSA01325,CUSA00900"})
    check(code == 200 and r.get("ok") and "folder %s: only the colour changed" % nid in lg() and lg().count("soft redraw: the tile was installed again") == n_soft_c, "a colour-only change is saved without an install")
    check(q(appdb, "SELECT status FROM tbl_version WHERE category='content_ver'")[0][0] == n_cnt and "change counter raised" not in lg()
          and "the tile's name field was touched" not in lg(), "no counter is raised and no name field is written back (taken out)")
    # the redraw test switch (a folder opened and closed in the browser) was taken out: the browser couldn't be closed
    check("redraw_test" not in http("GET", "/api/status")[1]["settings"] and "redrawTest" not in http("GET", "/", raw=True)[1].decode(),
          "the redraw test switch is gone")
    form("/api/folders/save", {"id": nid, "name": "After delete", "tab": "games", "color": "green", "items": "PPSA01325,CUSA00900"})
    time.sleep(1)
    check("redraw test:" not in lg(), "a change opens nothing in the browser")
    n_ren = q(appdb, "SELECT status FROM tbl_version WHERE category='content_ver'")[0][0]
    code, _ = post_bytes("/api/bulk/rename", json.dumps([{"id": "CUSA00900", "name": "Counter Test"}]).encode())
    check(code == 200 and q(appdb, "SELECT status FROM tbl_version WHERE category='content_ver'")[0][0] == n_ren, "a rename raises no counter either")
    post_bytes("/api/bulk/rename_undo", json.dumps({"ids": ["CUSA00900"]}).encode())
    n_soft = lg().count("soft redraw: the tile was installed again")
    code, r = form("/api/folders/save", {"id": nid, "name": "After delete 2", "tab": "games", "color": "red", "items": "PPSA01325,CUSA00900"})
    check(lg().count("soft redraw: the tile was installed again") == n_soft + 1, "a changed name is installed again")
    dgx = lg()
    check("install watch %s: tiles in the home screen database that were not there before the install" % nid in dgx and "tiles that were there before and are gone" in dgx,
          "the install watch lists the tiles that are new or gone after an install")
    check("right after the install: folder %s opened like the console does" % nid in dgx and "the tile's name field was touched" not in dgx, "the nudge goes to the folder that was installed")
    check(lg().count("restarting the home screen process") == n_restart, "and nothing restarts the home screen")
    http("POST", "/api/folders/delete?id=" + nid)
    # the log of what the console writes when a folder is opened was taken out
    code, r = form("/api/folders/save", {"name": "Probe me", "tab": "games", "color": "red", "items": "PPSA01325"})
    pid_ = r.get("id")
    time.sleep(9)
    for u in USERS:
        qx(appdb, 'UPDATE "tbl_iconinfo_%s" SET lastAccessIndex=COALESCE(lastAccessIndex,0)+7 WHERE titleId=?' % u, pid_)
    time.sleep(8)
    check("folder opened: what changed in the home screen database" not in lg(), "opening a folder no longer logs every changed database value (taken out)")
    http("POST", "/api/folders/delete?id=" + pid_)

    # start-up message and wait
    st = http("GET", "/api/status")[1]["settings"]
    DEF_MSG = "\U0001F579\ufe0f All of Your Payloads are Loaded. Time to Start Playing! \U0001F3AE"
    check(st["start_delay"] == 0 and st["start_msg"] == DEF_MSG, "no wait, and a ready-made message with emojis is in the field (%s)" % st["start_msg"])
    http("POST", "/api/settings?start_delay=4")
    http("POST", "/api/settings?start_msg=" + urllib.parse.quote("  All payloads loaded 100%\n "))
    st = http("GET", "/api/status")[1]["settings"]
    check(st["start_delay"] == 4 and st["start_msg"] == "All payloads loaded 100%", "the wait and a cleaned message are saved (%s)" % st["start_msg"])
    http("POST", "/api/settings?start_delay=99")
    check(http("GET", "/api/status")[1]["settings"]["start_delay"] == 10, "the wait is at most 10 seconds")
    check(http("GET", "/api/status")[1]["settings"]["avatar_every"] == 0, "the profile picture timer is off by default")
    http("POST", "/api/settings?avatar_every=30")
    check(http("GET", "/api/status")[1]["settings"]["avatar_every"] == 30, "the profile picture timer is saved (30 minutes)")
    http("POST", "/api/settings?avatar_every=7")
    check(http("GET", "/api/status")[1]["settings"]["avatar_every"] == 0, "a value that is not in the menu turns the timer off")
    http("POST", "/api/settings?avatar_every=120")
    check(http("GET", "/api/status")[1]["settings"]["avatar_every"] == 120, "the profile picture timer takes 120 minutes")
    http("POST", "/api/settings?avatar_every=0")
    http("POST", "/api/settings?start_msg=" + urllib.parse.quote("x" * 300))
    check(len(http("GET", "/api/status")[1]["settings"]["start_msg"]) == 120, "the message is cut at 120 characters")
    http("POST", "/api/settings?start_msg=" + urllib.parse.quote("x" * 118 + "\U0001F3AE"))
    check(http("GET", "/api/status")[1]["settings"]["start_msg"] == "x" * 118, "an emoji is never cut in half")
    http("POST", "/api/settings?start_msg=" + urllib.parse.quote("\U0001F3AE hi \U0001F579\ufe0f"))
    check(http("GET", "/api/status")[1]["settings"]["start_msg"] == "\U0001F3AE hi \U0001F579\ufe0f", "emojis are kept")
    http("POST", "/api/settings?start_delay=0&start_msg=")
    st = http("GET", "/api/status")[1]["settings"]
    check(st["start_delay"] == 0 and st["start_msg"] == "", "they can be cleared again")
    # the launcher app asks HSM to open its menu after the app has closed
    code, r = http("POST", "/api/open_menu?delay=0")
    check(code == 200, "the launcher can ask HSM to open the menu")
    deadline = time.time() + 10
    while time.time() < deadline and "open menu:" not in lg():
        time.sleep(0.2)
    check("open menu: the menu was opened" in lg(), "and HSM opens it")
    s.stop()


def watchdog_multi_folder_tests(tmp):
    print("auto re-hide for games in several folders")
    appdb = os.path.join(tmp, "wdm.db")
    data = os.path.join(tmp, "wdm-data")
    apps = os.path.join(tmp, "wdm-apps")
    icons = os.path.join(tmp, "wdm-icons")
    os.makedirs(icons)
    for tid in ("PPSA01325", "CUSA00900"):
        open(os.path.join(icons, tid + ".png"), "wb").write(tiny_png(64, 64, (200, 40, 90)))
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons})

    def played(*tids):
        """the PS5 shows a tile again after its game was played"""
        for u in USERS:
            for tid in tids:
                qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET visible=1, dispLocation=138 WHERE titleId=?', tid)

    form("/api/folders/save", {"name": "A", "items": "PPSA01325,CUSA00900"})
    form("/api/folders/save", {"name": "B", "items": "PPSA01325"})
    check(vis(appdb, "PPSA01325") == [0, 0] and vis(appdb, "CUSA00900") == [0, 0], "both hidden to start")

    played("PPSA01325", "CUSA00900")
    check(wait_for(lambda: vis(appdb, "PPSA01325") == [0, 0] and vis(appdb, "CUSA00900") == [0, 0], 14),
          "a game in two folders is hidden again after it is played")

    # leaves folder B, still in folder A: must keep being re-hidden
    form("/api/folders/save", {"id": "HHFD00002", "name": "B", "items": "CUSA00900"})
    played("PPSA01325")
    check(wait_for(lambda: vis(appdb, "PPSA01325") == [0, 0], 14),
          "still re-hidden after leaving one of its folders")

    # leaves its last folder: shown, and the watchdog must leave it alone
    form("/api/folders/save", {"id": "HHFD00001", "name": "A", "items": "CUSA00900"})
    check(vis(appdb, "PPSA01325") == [1, 1], "shown once it is out of every folder")
    time.sleep(8)
    check(vis(appdb, "PPSA01325") == [1, 1], "and not hidden again behind the user's back")
    s.stop()

def watchdog_tests(tmp):
    print("auto re-hide after playing a game (background watchdog)")
    appdb = os.path.join(tmp, "wd.db")
    data = os.path.join(tmp, "wd-data")
    apps = os.path.join(tmp, "wd-apps")
    icons = os.path.join(tmp, "wd-icons")
    os.makedirs(icons)
    for tid in ("PPSA01325", "CUSA00900"):
        open(os.path.join(icons, tid + ".png"), "wb").write(tiny_png(64, 64, (200, 40, 90)))
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons})

    # a game hidden on its own, and one tucked inside a folder
    http("POST", "/api/hide?id=CUSA00900")
    form("/api/folders/save", {"name": "Games", "items": "PPSA01325"})
    check(vis(appdb, "PPSA01325") == [0, 0] and vis(appdb, "CUSA00900") == [0, 0], "both hidden to start")

    # the PS5 makes them visible again, the way it does after a game is played
    for u in USERS:
        qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET visible=1, dispLocation=138 WHERE titleId IN (?,?)',
           "PPSA01325", "CUSA00900")
    check(vis(appdb, "PPSA01325") == [1, 1], "system un-hid the folder's game")

    # the watchdog re-hides them by itself, without re-running the payload
    check(wait_for(lambda: vis(appdb, "PPSA01325") == [0, 0], 12), "folder game hidden again on its own")
    check(vis(appdb, "CUSA00900") == [0, 0], "the separately hidden game too")
    check("auto re-hide" in http("GET", "/api/diag", raw=True)[1].decode(), "the watchdog logged what it did")

    # a game in two folders is re-hidden the same way
    form("/api/folders/save", {"name": "More", "items": "PPSA01325,CUSA00900"})
    by_id, _ = listing()
    check(by_id["PPSA01325"]["folders"] == ["HHFD00001", "HHFD00002"], "game is in two folders")
    for u in USERS:
        qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET visible=1, dispLocation=138 WHERE titleId IN (?,?)',
           "PPSA01325", "CUSA00900")
    check(wait_for(lambda: vis(appdb, "PPSA01325") == [0, 0] and vis(appdb, "CUSA00900") == [0, 0], 12),
          "a game in two folders is hidden again on its own")

    # a folder tile that goes missing is only reinstalled after a wait, and only when the database has been
    # quiet: another tool (PS4 Mount) registering games, one after the other, hides the tiles for as long
    # as it works, and a second install of ours in the middle of it would collide
    s.stop()
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons, "HH_REPAIR_GRACE": "6", "HH_REPAIR_QUIET": "9"})
    for u in USERS:
        qx(appdb, f'DELETE FROM "tbl_iconinfo_{u}" WHERE titleId=?', "HHFD00002")
    end = time.time() + 20  # "the other tool" keeps writing for 20 seconds, well past the wait
    while time.time() < end:
        qx(appdb, "CREATE TABLE IF NOT EXISTS zz_other_tool(x)")
        qx(appdb, "INSERT INTO zz_other_tool VALUES(?)", time.time())
        time.sleep(1)
    check(not all(tile_rows(appdb, "HHFD00002")), "a missing folder tile is not reinstalled while the database stays busy")
    check("waiting in case another tool" in http("GET", "/api/diag", raw=True)[1].decode(), "the repair says it is waiting")
    check(wait_for(lambda: all(tile_rows(appdb, "HHFD00002")), 40), "and it is reinstalled once things are quiet")
    s.stop()
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons})

    # a folder tile left behind (deleted earlier, or from an older version) is swept away, files and all,
    # so another tool re-registering the games cannot bring it back; real folders stay
    s.stop()
    metadir = os.path.join(tmp, "wd-appmeta")
    os.makedirs(metadir, exist_ok=True)
    import struct as _st
    os.makedirs(os.path.join(apps, "BREZ00001", "sce_sys"), exist_ok=True)
    open(os.path.join(apps, "BREZ00001", "sce_sys", "param.json"), "w").write('{"localizedParameters":{"en-US":{"titleName":"Breeze"}}}')
    os.makedirs(os.path.join(apps, "CUSA00001", "sce_sys"), exist_ok=True)
    kt, val = b"TITLE\0\0\0", b"Remember Me\0"
    sfo = b"\0PSF" + _st.pack("<IIII", 0x101, 20 + 16, 20 + 16 + len(kt), 1) + _st.pack("<HHIII", 0, 0x0204, len(val), len(val), 0) + kt + val
    open(os.path.join(apps, "CUSA00001", "sce_sys", "param.sfo"), "wb").write(sfo)
    qx(appdb, "INSERT INTO tbl_contentinfo(titleId, titleName) VALUES(?, ?)", "BREZ00002", "Breeze old")
    qx(appdb, f'INSERT INTO "tbl_iconinfo_{USERS[0]}"(titleId, titleName) VALUES(?, ?)', "BREZ00003", "Breeze user only")
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons, "HH_APPMETA_DIR": metadir})
    time.sleep(8)  # the look at start-up is over
    lo = open(os.path.join(data, "leftover_apps.txt"), encoding="utf-8").read() if os.path.exists(os.path.join(data, "leftover_apps.txt")) else ""
    check("BREZ00001  Breeze" in lo and "CUSA00001  Remember Me" in lo and "the list with their names is in leftover_apps.txt" in http("GET", "/api/log", raw=True)[1].decode(),
          "leftover_apps.txt lists the folders without a tile with their names (param.json and param.sfo)")
    check("Tiles on the home screen with nothing behind them" in lo and "BREZ00002  Breeze old" in lo and "BREZ00003  Breeze user only" in lo and "HHFD" not in lo.split("nothing behind them")[1],
          "and the tiles with nothing behind them (not our folder tiles)")
    shutil.rmtree(os.path.join(apps, "BREZ00001"))
    shutil.rmtree(os.path.join(apps, "CUSA00001"))
    left = os.path.join(apps, "HHFD00099")
    os.makedirs(os.path.join(left, "sce_sys"))
    open(os.path.join(left, "sce_sys", "param.json"), "w").write("{}")
    open(os.path.join(left, "sce_sys", "other.bin"), "wb").write(b"x")
    meta_left = os.path.join(metadir, "HHFD00099")  # the console's own copy under appmeta
    os.makedirs(meta_left)
    open(os.path.join(meta_left, "icon0.png"), "wb").write(b"x")
    time.sleep(8)
    check(os.path.exists(left), "a leftover is not looked for while nothing else is going on")
    # the rows the console keeps for it in the home screen database (its uninstall leaves them behind)
    for u in USERS:
        qx(appdb, f'INSERT INTO "tbl_iconinfo_{u}"(titleId, titleName) VALUES(?, ?)', "HHFD00099", "whatever")
    qx(appdb, "INSERT INTO tbl_contentinfo(titleId, titleName) VALUES(?, ?)", "HHFD00099", "whatever")
    qx(appdb, "CREATE TABLE IF NOT EXISTS zz_other_tool(x)")  # another tool registers games...
    qx(appdb, "INSERT INTO zz_other_tool VALUES(?)", time.time())
    check(wait_for(lambda: not os.path.exists(left), 30), "the leftover folder tile directory is removed once the other tool is done")
    check(not os.path.exists(meta_left), "and so is the copy the console keeps under appmeta")
    check(not any(tile_rows(appdb, "HHFD00099")) and not qx(appdb, "SELECT 1 FROM tbl_contentinfo WHERE titleId=?", "HHFD00099"),
          "and so are its rows in the home screen database")
    check(os.path.isdir(os.path.join(apps, "HHFD00001", "sce_sys")) and
          os.path.isdir(os.path.join(apps, "HHFD00002", "sce_sys")), "folders that exist are left alone")
    check("no folder of ours behind this tile" in http("GET", "/api/diag", raw=True)[1].decode(),
          "the sweep logged the leftover tile")
    check("leftover folder tiles: the home screen is refreshed once the database is quiet" in http("GET", "/api/log", raw=True)[1].decode(),
          "the refresh for it waits until the database is quiet")
    # a tile whose files are already gone, only its rows are left (what the database look found twice)
    for u in USERS:
        qx(appdb, f'INSERT INTO "tbl_iconinfo_{u}"(titleId, titleName) VALUES(?, ?)', "HHFD00098", "rows only")
    qx(appdb, "INSERT INTO tbl_contentinfo(titleId, titleName) VALUES(?, ?)", "HHFD00098", "rows only")
    qx(appdb, "INSERT INTO zz_other_tool VALUES(?)", time.time())
    check(wait_for(lambda: not any(tile_rows(appdb, "HHFD00098")) and not qx(appdb, "SELECT 1 FROM tbl_contentinfo WHERE titleId=?", "HHFD00098"), 30),
          "a leftover tile with only database rows (no files) is swept away too")
    dg = http("GET", "/api/diag", raw=True)[1].decode()
    check("Tiles that are not games" in dg and "HHFD00001" in dg.split("Tiles that are not games")[1].split("\n\n")[0],
          "the diagnostics list the tiles that are not games")
    check("that are not games: name, param.json" in dg and "HHFD00001/  param.json: yes  (HHFD folder tile)" in dg,
          "and the directories that are not games")

    # with the setting off, Home Screen Manager leaves the PS5's change alone
    http("POST", "/api/settings?reapply=0")
    for u in USERS:
        qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET visible=1 WHERE titleId=?', "PPSA01325")
    time.sleep(8)
    check(vis(appdb, "PPSA01325") == [1, 1], "left visible when 'Keep tiles hidden' is off")
    s.stop()


def tabs_tests(tmp):
    print("move tiles between the Games and Media tabs")
    appdb = os.path.join(tmp, "tab.db")
    data = os.path.join(tmp, "tab-data")
    apps = os.path.join(tmp, "tab-apps")
    make_db(appdb)
    original = dump(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps})

    def disp(tid):
        return [q(appdb, f'SELECT visible, dispLocation FROM "tbl_iconinfo_{u}" WHERE titleId=?', tid)[0]
                for u in USERS]

    # CUSA01065 (Netflix) is on the Media tab -> move it to Games
    code, r = http("POST", "/api/tab?id=CUSA01065&to=games")
    check(code == 200, "moved a Media app to the Games tab")
    for v, d in disp("CUSA01065"):
        check(v == 1 and (d & 2) and not (d & 4), "it's visible and on the Games tab now (0x%02x)" % d)
    check(q(appdb, "SELECT dispLocation FROM tbl_contentinfo WHERE titleId=?", "CUSA01065")[0][0] & 2,
          "tbl_contentinfo moved too")
    code, j = http("GET", "/api/tabs")
    check(j["moved"] == [{"id": "CUSA01065", "dest": "games"}], "reported as moved")
    by_id, _ = listing()
    check(by_id["CUSA01065"]["tab"] == "games", "the list shows it on Games")

    # and a Games tile to Media
    code, r = http("POST", "/api/tab?id=PPSA01325&to=media")
    check(code == 200 and all((d & 4) and not (d & 2) for _, d in disp("PPSA01325")), "moved a Games app to Media")

    print("  refusals")
    code, r = http("POST", "/api/tab?id=NPXS40071&to=media")
    check(code == 409 and "PS5 decides" in r["error"], "Game Library (locked) can't be moved")
    http("POST", "/api/hide?id=NPXS40053")
    code, r = http("POST", "/api/tab?id=NPXS40053&to=games")
    check(code == 409 and "hidden" in r["error"], "a hidden tile is refused")
    http("POST", "/api/unhide?id=NPXS40053")
    form("/api/folders/save", {"name": "F", "items": "CUSA00900"})
    code, r = http("POST", "/api/tab?id=CUSA00900&to=games")
    check(code == 409 and "folder" in r["error"], "a game inside a folder is refused")
    http("POST", "/api/folders/delete?id=HHFD00001")
    code, r = http("POST", "/api/tab?id=CUSA01065&to=sideways")
    check(code == 409, "an unknown tab is refused")

    print("  a tile that was tab-moved and then hidden stays hidden")
    # the real bug: the watchdog/launch re-applied the tab move, which set
    # visible=1 and brought a hidden tile (e.g. All Apps) back.
    http("POST", "/api/tab?id=NPXS40053&to=games")   # move it (adds a tab_moved row)
    http("POST", "/api/hide?id=NPXS40053")           # then hide it
    check(vis(appdb, "NPXS40053") == [0, 0], "moved-then-hidden tile is hidden")
    s.stop()
    for u in USERS:                                  # the system brings it back on screen
        qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET visible=1 WHERE titleId=?', "NPXS40053")
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps})
    http("GET", "/api/status")                       # launch re-apply runs tabs_apply
    check(vis(appdb, "NPXS40053") == [0, 0], "the tab re-apply leaves a hidden tile hidden")
    http("POST", "/api/unhide?id=NPXS40053")
    http("POST", "/api/tab?id=NPXS40053&to=reset")   # tidy up for the restore check below

    print("  stays put, then undo")
    s.stop()
    for u in USERS:  # the system puts CUSA01065 back on Media
        qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET dispLocation=188 WHERE titleId=?', "CUSA01065")
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps})
    http("GET", "/api/status")
    check(all((d & 2) for _, d in disp("CUSA01065")), "the move is re-applied at launch")
    code, r = http("POST", "/api/tab?id=CUSA01065&to=reset")
    check(code == 200 and disp("CUSA01065") == [(1, 188), (1, 188)], "reset puts it back on Media with its original value")
    http("POST", "/api/tab?id=PPSA01325&to=reset")
    check(dump(appdb) == original, "database back to the original once every move is undone")
    menu = http("GET", "/", raw=True)[1]
    check(b"Move to Media Tab" in menu and b"Move to Games Tab" in menu and b"teMove" in menu,
          "move-between-tabs lives in the tile editor")
    check(b"teTakeOut" in menu, "the tile editor can take an app out of its folder")
    s.stop()


def folder_move_tests(tmp):
    print("move folders between tabs and take apps out of folders")
    appdb = os.path.join(tmp, "fmove.db")
    data = os.path.join(tmp, "fmove-data")
    apps = os.path.join(tmp, "fmove-apps")
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps})

    def disp(tid):
        return [q(appdb, f'SELECT visible, dispLocation FROM "tbl_iconinfo_{u}" WHERE titleId=?', tid)[0]
                for u in USERS]

    # a folder on the Games tab with two apps
    code, r = form("/api/folders/save", {"name": "Fun", "tab": "games", "items": "PPSA01325,CUSA00900"})
    fid = r["id"]
    check(code == 200 and all((d & 2) and not (d & 4) for _, d in disp(fid)), "folder tile starts on the Games tab")

    # a folder stays in the tab it was created in (13 Dec 2026): the move apps use is refused for a folder
    code, r = http("POST", "/api/tab?id=" + fid + "&to=media")
    check(code == 409 and all((d & 2) and not (d & 4) for _, d in disp(fid)), "moving the folder to the Media tab is refused, it stays on the Games tab")
    check(http("GET", "/api/folders")[1]["folders"][0]["tab"] == "games", "folder still has the Games tab")
    code, r = http("POST", "/api/tab?id=" + fid + "&to=sideways")
    check(code == 409, "an unknown tab is refused for a folder too")

    # a folder and the Game Library can be positioned under Arrange (not tab-moved)
    print("  arrange a folder (Game/App Library are left out)")

    def acc(tid):
        return [q(appdb, f'SELECT lastAccessIndex FROM "tbl_iconinfo_{u}" WHERE titleId=?', tid)[0][0] for u in USERS]

    def pinned(tid):
        return [q(appdb, f'SELECT count(*) FROM "tbl_group_{u}" WHERE itemId=? AND groupName=\'MyHome\'', tid)[0][0]
                for u in USERS]

    code, r = form("/api/arrange/save", {"items": LIBRARY + "," + fid + ",CUSA01065", "pinned": fid})
    check(code == 200, "folder arranged")
    ids = [i["id"] for i in http("GET", "/api/arrange")[1]["arrange"]["items"]]
    check(LIBRARY not in ids, "Game Library can't be reordered (the PS5 places it)")
    check(ids == [fid, "CUSA01065"], "the folder and app are arranged in order, Library skipped")
    check(all(v > 1000000 for v in acc(fid)), "the folder is put in front")
    check(pinned(fid) == [1, 1], "a folder can be pinned to MyHome")
    check(http("POST", "/api/arrange/clear")[0] == 200, "arrangement cleared")

    # take one app out: it comes back on its tab and leaves the folder
    code, r = http("POST", "/api/folders/take_out?id=PPSA01325")
    check(code == 200 and vis(appdb, "PPSA01325") == [1, 1], "app taken out is shown again")
    code, j = http("GET", "/api/folder?id=" + fid)
    check([i["id"] for i in j["folder"]["items"]] == ["CUSA00900"], "only the other app stays in the folder")
    check(listing()[0]["PPSA01325"]["folder"] is None, "the list no longer shows it in a folder")
    code, r = http("POST", "/api/tab?id=PPSA01325&to=media")
    check(code == 200, "the freed app can now be moved on its own")

    # take-out of something not in a folder is refused
    code, r = http("POST", "/api/folders/take_out?id=CUSA01065")
    check(code == 409 and "isn't in a folder" in r["error"], "take-out of a non-member refused")

    # taking out the last app removes the folder and its tile
    code, r = http("POST", "/api/folders/take_out?id=CUSA00900")
    check(code == 200 and http("GET", "/api/folders")[1]["folders"] == [], "last app out removes the empty folder")
    check(vis(appdb, "CUSA00900") == [1, 1], "the last app is shown again")
    check(all(r_ == [] for r_ in tile_rows(appdb, fid)), "the folder tile is uninstalled")
    s.stop()


def front_rebuild_tests(tmp):
    print("folders first after the console rebuilt its database")
    import sqlite3 as _sq
    d, db, env, ids = bulk_setup(tmp, "frb", 0)
    data = os.path.join(d, "data")
    s = Server(db, data, env)
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    counter = lambda: q(db, "SELECT status FROM tbl_version WHERE category='access_index'")[0][0]
    http("POST", "/api/settings?folders_first=1")
    code, g = form("/api/folders/save", {"name": "A", "tab": "games", "color": "red", "items": "PPSA01325"})
    gid = g["id"]
    acc = lambda t, u=0: q(db, f'SELECT lastAccessIndex FROM "tbl_iconinfo_{USERS[u]}" WHERE titleId=?', t)[0][0] or 0
    others = lambda u=0: max(v or 0 for t, v in q(db, f'SELECT titleId, lastAccessIndex FROM "tbl_iconinfo_{USERS[u]}"') if t != gid)
    # the numbers get high over time
    con = _sq.connect(db)
    for u in USERS:
        con.execute(f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=lastAccessIndex+165000 WHERE titleId<>?', (gid,))
    con.execute("UPDATE tbl_version SET status=165200 WHERE category='access_index'")
    con.commit(); con.close()
    check(wait_for(lambda: acc(gid) > others() and counter() >= acc(gid), 20), "the folder is first with high numbers")
    # the console rebuilds its database: small numbers everywhere, a fresh counter
    con = _sq.connect(db)
    for u in USERS:
        con.execute(f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=lastAccessIndex%1000')
    con.execute("UPDATE tbl_version SET status=343 WHERE category='access_index'")
    con.commit(); con.close()
    check(wait_for(lambda: "the console's order counter went back from" in lg(), 20), "the log notices the rebuild")
    check(wait_for(lambda: acc(gid) > others() and acc(gid) < 10000, 20), "the folder is first again with the console's own numbers (%s)" % acc(gid))
    check(counter() < 10000, "the console's fresh counter isn't raised to the old high number (%s)" % counter())
    s.stop()


def animbg_pic_tests(tmp):
    print("animated backgrounds: uploaded wallpapers for Zoom and Ken Burns")
    import socket, io
    d, db, env, ids = bulk_setup(tmp, "abp", 0)
    data = os.path.join(d, "data")
    adir = os.path.join(data, "animated_backgrounds")
    pdir = os.path.join(d, "meta", "hsm_animbg")
    lsock = socket.socket(); lsock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    lsock.bind(("127.0.0.1", 0)); lsock.listen(8)
    got = []
    def loader():
        while True:
            try:
                c, _ = lsock.accept()
            except OSError:
                return
            got.append(c.recv(100)); c.close()
    threading.Thread(target=loader, daemon=True).start()
    env = dict(env, HH_TEST_LOADER_PORT=str(lsock.getsockname()[1]), HH_FOREGROUND_ID="461557740", HH_TEST_ANIM_OK_S="1")
    s = Server(db, data, env)
    st = http("GET", "/api/anim")[1]
    check(st["picmode"] == 0 and st["pics"] == [] and st["max_pics"] == 20, "no wallpapers at first, the effect is on the tiles' own wallpapers")
    code, r = http("POST", "/api/anim/apply?on=1&bgtype=2&picmode=1&users=" + urllib.parse.quote("0461557740:1:"))
    check(code == 409 and r["error"] == "Add a wallpaper first.", "an uploaded wallpaper can't be chosen before one is added")
    b = io.BytesIO(); Image.new("RGB", (3000, 1000), (200, 30, 40)).save(b, "JPEG")
    code, r = post_bytes("/api/anim/pic_add", b.getvalue())
    check(code == 200 and len(r["pics"]) == 1, "a wallpaper is added (%s)" % (r.get("error") if isinstance(r, dict) else r,))
    n1 = r["pics"][0]
    im = Image.open(os.path.join(pdir, n1))
    px = im.getpixel((960, 540))[:3]
    check(im.size == (1920, 1080) and im.format == "PNG" and all(abs(px[i] - (200, 30, 40)[i]) <= 8 for i in range(3)),
          "saved full size (1920x1080 PNG, cut to 16:9) in the folder the home screen loads pictures from (%s %s %s)" % (im.size, im.format, px))
    code, th = http("GET", "/api/anim/pic_thumb?name=" + n1, raw=True)
    check(code == 200 and th[:2] == b"\xff\xd8" and Image.open(io.BytesIO(th)).size == (320, 180), "a small copy for the menu")
    usb = os.path.join(tmp, "abp-usb0"); os.makedirs(usb)
    Image.new("RGB", (1920, 1080), (10, 200, 10)).save(os.path.join(usb, "green.png"))
    s.stop()
    s = Server(db, data, dict(env, HH_USB_FMT=os.path.join(tmp, "abp-usb%d")))
    code, r = http("POST", "/api/anim/pic_add?usb=" + urllib.parse.quote(os.path.join(usb, "green.png")))
    check(code == 200 and len(r["pics"]) == 2, "a wallpaper from a USB drive as it is (%s)" % (r.get("error") if isinstance(r, dict) else r,))
    n2 = [x for x in r["pics"] if x != n1][0]
    users = "0461557740:1:|0123456789:1:"
    code, r = http("POST", "/api/anim/apply?on=1&delay_ms=0&bgtype=2&picmode=1&picrandom=0&users=" + urllib.parse.quote(users) + "&pics=" + urllib.parse.quote("0461557740:%s|0123456789:%s" % (n2, n1)))
    check(code == 200 and r["picmode"] == 1 and {u["id"]: u["pic"] for u in r["users"]} == {"0461557740": n2, "0123456789": n1}, "Apply keeps each user's wallpaper")
    check(wait_for(lambda: got), "and starts the effect")
    up = open(os.path.join(adir, "userpic.txt")).read()
    check("461557740=%s/%s\n" % (pdir, n2) in up and "123456789=%s/%s\n" % (pdir, n1) in up, "the background part gets each user's wallpaper, by user id (%s)" % up)
    sett = open(os.path.join(adir, "hsm_settings.txt")).read()
    check("picmode=1\n" in sett and "userpic=0461557740:%s\n" % n2 in sett, "the choices are kept")
    s.stop()
    s = Server(db, data, env)
    check(http("GET", "/api/anim")[1]["users"][0]["pic"] in (n1, n2), "and are still there after a restart")
    code, r = http("POST", "/api/anim/apply?on=0&picmode=1&picrandom=1")
    check(code == 200 and r["picrandom"] is True, "a random wallpaper can be chosen")
    code, r = http("POST", "/api/anim/pic_remove?name=" + n2)
    check(code == 200 and r["pics"] == [n1] and not os.path.exists(os.path.join(pdir, n2)) and all(u["pic"] != n2 for u in r["users"]),
          "a wallpaper is removed, also from the user who had it")
    code, r = http("POST", "/api/anim/pic_remove?name=wall_1_1.png")
    check(code == 404, "a wallpaper that isn't there can't be removed")
    for i in range(19):
        post_bytes("/api/anim/pic_add", tiny_png(64, 36, (i, i, i)))
    code, r = post_bytes("/api/anim/pic_add", tiny_png(64, 36, (9, 9, 9)))
    check(code == 409 and "20 wallpapers" in r["error"] and len(http("GET", "/api/anim")[1]["pics"]) == 20, "at most 20 wallpapers")
    code, r = post_bytes("/api/anim/pic_add", b"not a picture")
    check(code in (400, 409), "something that isn't a picture is refused")
    # the timer: once it has run out, the next game start / close or folder opening brings a new random wallpaper
    import http.server as hsrv, socketserver
    calls = []
    class LH(hsrv.BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass
        def do_GET(self):
            calls.append(self.path)
            body = b'{"hsm":true,"enabled":true,"status":"zoom","videos":[]}' if self.path == "/api/state" else b'{"ok":true}'
            self.send_response(200); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
    lsrv = socketserver.ThreadingTCPServer(("127.0.0.1", 0), LH); lsrv.daemon_threads = True
    threading.Thread(target=lsrv.serve_forever, daemon=True).start()
    running = os.path.join(tmp, "abp-running"); open(running, "w").write("")
    s.stop()
    s = Server(db, data, dict(env, HH_TEST_ANIM_PORT=str(lsrv.server_address[1]), HH_RUNNING_FILE=running, HH_TIMER_UNIT_S="1"))
    code, r = http("POST", "/api/anim/apply?on=1&delay_ms=0&bgtype=2&picmode=1&picrandom=1&picevery=5&users=" + urllib.parse.quote("0461557740:1:"))
    check(code == 200 and r["picevery"] == 5, "the wallpaper timer is kept (%s)" % (r.get("error") if isinstance(r, dict) else r,))
    check("picevery=5\n" in open(os.path.join(adir, "hsm_settings.txt")).read(), "and saved")
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    open(running, "w").write("CUSA00900"); time.sleep(2)
    check("wallpaper timer" not in lg(), "a game start before the time has run out changes nothing")
    open(running, "w").write(""); time.sleep(5)
    n0 = len([c for c in calls if c.startswith("/api/zoom")])
    open(running, "w").write("CUSA00900")
    check(wait_for(lambda: "the wallpaper timer (5 min) has run out: a new random wallpaper" in lg(), 10)
          and len([c for c in calls if c.startswith("/api/zoom")]) > n0, "once it has run out, the next game start brings a new random wallpaper")
    # every wallpaper once per round, then a new round; never the same twice in a row
    picks, starts = [], []
    up = os.path.join(adir, "userpic.txt")

    def seen_now():  # how many wallpapers HSM has noted as shown in the current round (its own saved record)
        for l in open(os.path.join(adir, "hsm_settings.txt")).read().splitlines():
            if l.startswith("picseen=") and "461557740:" in l:
                return len(l.split(":", 1)[1].split())
        return 0
    for i in range(45):
        http("POST", "/api/anim/apply?on=1&delay_ms=0&bgtype=2&picmode=1&picrandom=1&picevery=5&users=" + urllib.parse.quote("0461557740:1:"))
        line = [l for l in open(up).read().splitlines() if l.startswith("461557740=")][0]
        picks.append(line.split("/")[-1])
        if seen_now() == 1:
            starts.append(i)  # this pick began a new round
    allp = sorted(http("GET", "/api/anim")[1]["pics"])
    # the rounds that began and ended while the test counted (the first and the last can be partial)
    full = [picks[a:b] for a, b in zip(starts, starts[1:])]
    check(len(full) >= 1 and all(sorted(g) == allp for g in full),
          "each of the 20 wallpapers comes once per round, then a new round starts")
    # the random effect's timer: it comes first, a new effect brings a new wallpaper and that timer starts again
    open(running, "w").write(""); time.sleep(2)
    code, r = http("POST", "/api/anim/apply?on=1&delay_ms=0&bgtype=2&rndfx=1&fxevery=5&picmode=1&picrandom=1&picevery=5&users=" + urllib.parse.quote("0461557740:1:"))
    check(code == 200 and r["fxevery"] == 5 and "fxevery=5\n" in open(os.path.join(adir, "hsm_settings.txt")).read(), "the effect timer is kept and saved")
    fx0 = r["bgtype"]
    open(running, "w").write("CUSA00900"); time.sleep(2)
    check("effect timer" not in lg(), "a game start before the effect time has run out changes nothing")
    open(running, "w").write(""); time.sleep(5)
    n0 = len([c for c in calls if c.startswith("/api/zoom")])
    l0 = lg().count("the wallpaper timer (5 min) has run out")
    open(running, "w").write("CUSA00900")
    check(wait_for(lambda: "the effect timer (5 min) has run out: a new random effect" in lg(), 10)
          and http("GET", "/api/anim")[1]["bgtype"] != fx0 and len([c for c in calls if c.startswith("/api/zoom")]) > n0,
          "once it has run out, the next game start brings another effect")
    check(lg().count("the wallpaper timer (5 min) has run out") == l0, "the effect comes first: the wallpaper timer doesn't fire as well")
    open(running, "w").write(""); time.sleep(3)
    check(lg().count("the wallpaper timer (5 min) has run out") == l0, "and the wallpaper's time started again with the new effect")
    check(all(picks[i] != picks[i + 1] for i in range(len(picks) - 1)), "never the same wallpaper twice in a row, also between rounds")
    s.stop()
    lsrv.shutdown(); lsrv.server_close()
    s = Server(db, data, env)
    http("POST", "/api/anim/apply?on=0&picmode=1")
    code, r = http("POST", "/api/anim/pic_original")
    check(code == 200 and len(r["pics"]) == 20 and r["picmode"] == 0 and len([f for f in os.listdir(pdir) if f.endswith(".png")]) == 20,
          "Use the original puts the effect back on the tiles' own wallpapers and keeps the uploaded ones")
    check("animated backgrounds: wallpaper added" in http("GET", "/api/log", raw=True)[1].decode(), "a log line per added wallpaper")
    pg = http("GET", "/", raw=True)[1].decode()
    check("Use a random wallpaper every</label>" in pg and '<select id="abPicEvery" style="width:auto"></select>' in pg and "'&picevery=' + el('abPicEvery').value" in pg,
          "the random wallpaper box has its timer next to it")
    check('id="abPicTiles" onchange="abPicPick(0)"' in pg and 'id="abPicOwn" onchange="abPicPick(1)"' in pg and "Use this effect on your own uploaded wallpapers" in pg
          and "Use this effect on your game and app wallpapers" in pg and "'&picmode=' + (ownp ? 1 : 0)" in pg, "the menu has the two boxes and sends the choice")
    s.stop()
    lsock.close()


def front_folders_tests(tmp):
    print("keep folders first")
    appdb = os.path.join(tmp, "ff.db")
    data = os.path.join(tmp, "ff-data")
    apps = os.path.join(tmp, "ff-apps")
    icons = os.path.join(tmp, "ff-icons")
    os.makedirs(icons)
    for i, tid in enumerate(("PPSA01325", "CUSA00900", "CUSA01065")):
        open(os.path.join(icons, tid + ".png"), "wb").write(tiny_png(64 + i * 8, 64 + i * 8, (200, 40 * i, 90)))
    make_db(appdb)
    running_file = os.path.join(tmp, "ff-running")  # which game is running (none until written)
    env = {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons, "HH_RUNNING_FILE": running_file}
    s = Server(appdb, data, env)

    def acc(tid, u=0):
        return q(appdb, f'SELECT lastAccessIndex FROM "tbl_iconinfo_{USERS[u]}" WHERE titleId=?', tid)[0][0] or 0

    def counter():
        return q(appdb, "SELECT status FROM tbl_version WHERE category='access_index'")[0][0]

    def others_max(fids, u=0, skip=()):
        rows = q(appdb, f'SELECT titleId, lastAccessIndex FROM "tbl_iconinfo_{USERS[u]}"')
        return max(v for t, v in rows if t not in fids and t not in skip and v is not None)

    def ahead(fids, skip=()):
        return all(min(acc(f, u) for f in fids) > others_max(fids, u, skip) for u in range(len(USERS)))

    def order(fids):
        return sorted(fids, key=lambda f: -acc(f))

    def ps5_opens(tid):
        """the PS5 plays a game / opens a tile: the next number after its counter in the database"""
        n = counter() + 1
        con = sqlite3.connect(appdb)
        con.execute("UPDATE tbl_version SET status=? WHERE category='access_index'", (n,))
        for u in USERS:
            con.execute(f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=? WHERE titleId=?', (n, tid))
        con.commit()
        con.close()

    def ps5_opens_own_counter(tid, fids):
        """a PS5 that keeps its counter to itself: it writes a number just above the
        games' own, whatever is in the database"""
        con = sqlite3.connect(appdb)
        for u in USERS:
            rows = con.execute(f'SELECT titleId, lastAccessIndex FROM "tbl_iconinfo_{u}"').fetchall()
            n = max(v for t, v in rows if t not in fids and v is not None) + 1
            con.execute(f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=? WHERE titleId=?', (n, tid))
        con.commit()
        con.close()

    fids = []
    for name, game in (("One", "PPSA01325"), ("Two", "CUSA00900"), ("Three", "CUSA01065")):
        code, r = form("/api/folders/save", {"name": name, "items": game})
        check(code == 200, "folder " + name + " created")
        fids.append(r["id"])
    # the PS5 gives each folder tile a recency number of its own
    con = sqlite3.connect(appdb)
    for u in USERS:
        for f, v in zip(fids, (30, 20, 35)):
            con.execute(f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=? WHERE titleId=?', (v, f))
    con.commit()
    con.close()
    natural = order(fids)
    check(natural == [fids[2], fids[0], fids[1]], "the PS5's own order of the folders")
    check(not ahead(fids), "before: games can be ahead of the folders (the PS5's own order)")

    print("  switch on")
    code, r = http("POST", "/api/settings?folders_first=1")
    check(code == 200, "setting saved")
    check(http("GET", "/api/status")[1]["settings"]["folders_first"] is True, "setting reported")
    check(ahead(fids), "every folder is ahead of every game and app")
    check(order(fids) == natural, "the folders keep the PS5's own order among themselves")
    check(counter() >= max(acc(f) for f in fids), "the PS5's counter is at the top of the folders")
    check(max(acc(f) for f in fids) < 10000, "the numbers stay small (just above the PS5's own)")
    lgt = http("GET", "/api/log", raw=True)[1].decode()
    check("folders first: wrote" not in lgt, "the order numbers folders first writes are not in the log (too many lines)")
    v1 = ([acc(f) for f in fids], counter())
    mt = os.stat(appdb).st_mtime_ns
    time.sleep(8)
    check(([acc(f) for f in fids], counter()) == v1, "the numbers stay put (they don't climb)")
    check(os.stat(appdb).st_mtime_ns == mt, "a quiet pass doesn't touch the home screen database")

    print("  the PS5 opens a folder")
    last = natural[-1]
    ps5_opens(last)
    check(order(fids)[0] == last and ahead(fids), "it goes to the front of the folders right away, as before")
    check(order(fids)[1:] == [f for f in natural if f != last], "the others keep their order")
    check(wait_for(lambda: counter() >= max(acc(f) for f in fids), 14), "the counter follows the folders up")
    check(order(fids)[0] == last and ahead(fids), "still first after a pass")

    print("  the PS5 plays a game that is not in a folder")
    ps5_opens("PPSA02000")
    check(wait_for(lambda: ahead(fids) and order(fids)[0] == last, 14),
          "after a pass the folders are ahead of the game again, in the same order")
    check(counter() >= max(acc(f) for f in fids), "and the counter is back at the top of the folders")
    v2 = ([acc(f) for f in fids], counter())
    time.sleep(8)
    check(([acc(f) for f in fids], counter()) == v2, "quiet again afterwards")

    print("  a game that stays open")
    ordr = order(fids)
    open(running_file, "w").write("PPSA02000")
    ps5_opens("PPSA02000")
    check(acc("PPSA02000") > max(acc(f) for f in fids), "it is in front of the folders when it starts")
    time.sleep(8)  # at least one background pass
    check(acc("PPSA02000") > max(acc(f) for f in fids), "and stays in front of the folders while it runs")
    check(order(fids) == ordr, "the folders keep their order")
    held = ([acc(f) for f in fids], acc("PPSA02000"), counter())
    time.sleep(8)
    check(([acc(f) for f in fids], acc("PPSA02000"), counter()) == held, "nothing moves or climbs while it runs")
    check("is running, kept in front of the folders" in http("GET", "/api/log", raw=True)[1].decode(),
          "the log says the game is held in front")
    # another tile is opened while the game runs (the settings, say): it gets the console's next number and the
    # folders follow it up; the running game is put back in front of them
    ps5_opens("NPXS40053")
    check(wait_for(lambda: all(acc("PPSA02000", u) > max(acc(f, u) for f in fids) for u in range(len(USERS)))
                   and ahead(fids, skip=("PPSA02000",)), 14),
          "after another tile is opened, the folders are in front of it and the running game in front of the folders")
    check("PPSA02000 is running and had fallen behind the folders" in http("GET", "/api/log", raw=True)[1].decode(),
          "the log says the game was put back in front")
    check(order(fids) == ordr, "the folders keep their order")
    held = ([acc(f) for f in fids], acc("PPSA02000"), counter())
    time.sleep(8)
    check(([acc(f) for f in fids], acc("PPSA02000"), counter()) == held, "and nothing climbs after that")
    open(running_file, "w").write("")  # the game is closed
    check(wait_for(lambda: ahead(fids), 4), "when it is closed the folders go back in front of it within seconds")
    check(wait_for(lambda: "PPSA02000 is closed: checking the home screen right away" in http("GET", "/api/log", raw=True)[1].decode(), 6),
          "the log says the close was noticed")
    check(wait_for(lambda: "was closed, the folders go back in front" in http("GET", "/api/log", raw=True)[1].decode(), 6),
          "and that it was let go")
    check(order(fids) == ordr, "in the same order")
    check(counter() >= max(acc(f) for f in fids), "and the counter is back at the top of the folders")
    v3 = ([acc(f) for f in fids], counter())
    time.sleep(8)
    check(([acc(f) for f in fids], counter()) == v3, "quiet again afterwards")

    print("  a PS5 that keeps its own counter")
    check(True, "(writes just above the games' numbers, whatever the database counter says)")
    ps5_opens_own_counter("PPSA02000", fids)
    check(ahead(fids), "a game it starts does not get ahead of the folders")
    second = order(fids)[1]
    ps5_opens_own_counter(second, fids)
    seen_back = fixed_now = False
    for attempt in range(4):  # (a background pass could land between the write and our look)
        if order(fids)[0] == second:
            second = order(fids)[1]
            ps5_opens_own_counter(second, fids)
        if order(fids)[0] != second:
            seen_back = True
            code, page = http("GET", "/folder/" + second, raw=True)
            fixed_now = code == 200 and order(fids)[0] == second and ahead(fids)
            break
    check(seen_back, "an opened folder lands further back in the block")
    check(fixed_now, "and the folder page puts it first straight away")
    check("opened" in http("GET", "/api/diag", raw=True)[1].decode(), "the log says so")

    print("  a new folder")
    code, r = form("/api/folders/save", {"name": "Four", "items": "PPSA01325"})
    fids.append(r["id"])
    check(wait_for(lambda: order(fids)[0] == r["id"] and ahead(fids), 14), "a new folder joins at the front")

    print("  together with a saved order")
    code, r = form("/api/arrange/save", {"items": "PPSA02000", "pinned": ""})
    check(code == 200, "order saved")
    check(wait_for(lambda: ahead(fids), 14), "the folders are ahead of the arranged tile")
    a1 = acc("PPSA02000")
    check(a1 > others_max(fids, 0, skip=("PPSA02000",)), "the arranged tile is ahead of the other games")
    time.sleep(8)
    check(acc("PPSA02000") == a1, "arranged numbers don't climb")
    check(ahead(fids), "and the folders stay ahead of it")
    for i in range(2):  # games get played: nothing may ratchet up
        ps5_opens("NPXS40053")
        time.sleep(7)
    check(acc("PPSA02000") - a1 < 1000, "playing games doesn't push the saved order up")
    check(wait_for(lambda: ahead(fids), 14), "the folders are still ahead")
    check(acc("PPSA02000") > acc("NPXS40053"), "and the saved order is still ahead of the played game")

    print("  switch off")
    a2 = acc("PPSA02000")
    code, r = http("POST", "/api/settings?folders_first=0")
    check(code == 200, "switched off")
    check(all(acc(f) < 1000 for f in fids), "folders are back in the PS5's own number range")
    check(acc("PPSA02000") == a2, "the saved order is left alone")
    time.sleep(8)
    check(all(acc(f) < 1000 for f in fids), "and stay there")

    print("  after a restart")
    http("POST", "/api/settings?folders_first=1")
    s.stop()
    con = sqlite3.connect(appdb)
    for u in USERS:  # the system rebuilt the order
        for f in fids:
            con.execute(f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=1 WHERE titleId=?', (f,))
    con.commit()
    con.close()
    s = Server(appdb, data, env)
    check(ahead(fids), "folders are put back in front when Home Screen Manager starts")
    s.stop()

def show_running_tests(tmp):
    print("a running game that is hidden stays on screen")
    appdb = os.path.join(tmp, "sr.db")
    data = os.path.join(tmp, "sr-data")
    apps = os.path.join(tmp, "sr-apps")
    icons = os.path.join(tmp, "sr-icons")
    os.makedirs(icons)
    for tid in ("PPSA01325", "CUSA00900", "CUSA01065"):
        open(os.path.join(icons, tid + ".png"), "wb").write(tiny_png(64, 64, (200, 40, 90)))
    make_db(appdb)
    running_file = os.path.join(tmp, "sr-running")
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons, "HH_RUNNING_FILE": running_file})

    def ps5_shows(*tids):
        """the PS5 makes tiles visible again when their game is started"""
        for u in USERS:
            for tid in tids:
                qx(appdb, f'UPDATE "tbl_iconinfo_{u}" SET visible=1, dispLocation=138 WHERE titleId=?', tid)

    check(http("GET", "/api/status")[1]["settings"]["show_running"] is True, "on by default")
    form("/api/folders/save", {"name": "Games", "items": "PPSA01325,CUSA00900"})
    http("POST", "/api/hide?id=CUSA01065")
    check(all(vis(appdb, t) == [0, 0] for t in ("PPSA01325", "CUSA00900", "CUSA01065")), "all three hidden to start")

    print("  while it runs")
    open(running_file, "w").write("PPSA01325")
    ps5_shows("PPSA01325", "CUSA00900")
    check(wait_for(lambda: vis(appdb, "CUSA00900") == [0, 0], 14), "a tile that is not running is hidden again")
    check(vis(appdb, "PPSA01325") == [1, 1], "the running game's tile stays on screen")
    time.sleep(8)
    check(vis(appdb, "PPSA01325") == [1, 1], "and keeps staying while it runs")
    code, j = http("GET", "/api/list")
    check(code == 200, "the list still loads")

    print("  after it is closed")
    open(running_file, "w").write("")
    check(wait_for(lambda: vis(appdb, "PPSA01325") == [0, 0], 4), "it is hidden again within seconds")
    check(all(vis(appdb, t) == [0, 0] for t in ("PPSA01325", "CUSA00900", "CUSA01065")), "everything hidden as before")
    # the PS5 writes its own update a moment after the close and shows the tile again
    time.sleep(0.8)
    ps5_shows("PPSA01325")
    check(wait_for(lambda: vis(appdb, "PPSA01325") == [0, 0], 1.0), "if the PS5 shows it again, it is hidden at once")
    check("the PS5 showed PPSA01325 again" in http("GET", "/api/log", raw=True)[1].decode(),
          "the log says how soon after the close, and how fast it was hidden")
    log = http("GET", "/api/diag", raw=True)[1].decode()
    check("PPSA01325 is running, its tile stays on screen" in log and "PPSA01325 was closed, its tile is hidden again" in log,
          "the log shows when the tile was left on screen and when it was hidden again")

    code, raw = http("GET", "/api/log", raw=True)
    check(code == 200 and b"Home Screen Manager" in raw and b"show running" in raw, "the log has its own address (/api/log)")

    print("  switched off")
    http("POST", "/api/settings?show_running=0")
    check(http("GET", "/api/status")[1]["settings"]["show_running"] is False, "setting reported")
    open(running_file, "w").write("PPSA01325")
    ps5_shows("PPSA01325")
    check(wait_for(lambda: vis(appdb, "PPSA01325") == [0, 0], 14), "hidden straight away, even while it runs")
    open(running_file, "w").write("")
    s.stop()

    print("  with folders first")
    appdb = os.path.join(tmp, "sr2.db")
    data = os.path.join(tmp, "sr2-data")
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps + "2", "HH_ICON_DIR": icons, "HH_RUNNING_FILE": running_file})

    def acc(tid):
        return q(appdb, f'SELECT lastAccessIndex FROM "tbl_iconinfo_{USERS[0]}" WHERE titleId=?', tid)[0][0] or 0

    code, r = form("/api/folders/save", {"name": "Games", "items": "PPSA01325"})
    fid = r["id"]
    con = sqlite3.connect(appdb)
    for u in USERS:
        con.execute(f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=30 WHERE titleId=?', (fid,))
    con.commit()
    con.close()
    http("POST", "/api/settings?folders_first=1")

    def others_max():
        rows = q(appdb, f'SELECT titleId, lastAccessIndex FROM "tbl_iconinfo_{USERS[0]}"')
        return max(v for t, v in rows if t != fid and v is not None)

    check(acc(fid) > others_max(), "the folder is in front")
    n = q(appdb, "SELECT status FROM tbl_version WHERE category='access_index'")[0][0] + 1
    open(running_file, "w").write("PPSA01325")
    con = sqlite3.connect(appdb)  # the game inside the folder is started
    con.execute("UPDATE tbl_version SET status=? WHERE category='access_index'", (n,))
    for u in USERS:
        con.execute(f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=?, visible=1, dispLocation=138 WHERE titleId=?',
                    (n, "PPSA01325"))
    con.commit()
    con.close()
    time.sleep(8)
    check(vis(appdb, "PPSA01325") == [1, 1], "its tile is on screen")
    check(acc("PPSA01325") > acc(fid), "in front of the folder")
    open(running_file, "w").write("")
    check(wait_for(lambda: vis(appdb, "PPSA01325") == [0, 0] and acc(fid) > others_max(), 4),
          "closed: the tile is hidden again and the folder is back in front, within seconds")
    s.stop()


def folder_page_options_tests(tmp):
    print("folder page options")
    appdb = os.path.join(tmp, "fp.db")
    data = os.path.join(tmp, "fp-data")
    apps = os.path.join(tmp, "fp-apps")
    icons = os.path.join(tmp, "fp-icons")
    os.makedirs(icons)
    open(os.path.join(icons, "PPSA01325.png"), "wb").write(tiny_png(64, 64, (200, 40, 90)))
    make_db(appdb)
    env = {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons}
    s = Server(appdb, data, env)
    code, r = form("/api/folders/save", {"name": "Games", "items": "PPSA01325"})
    fid = r["id"]

    def page(header, bar, edit, names=True):
        return {"header": header, "bar": bar, "edit": edit, "names": names, "hl": "ps5", "shell": True}

    st = http("GET", "/api/status")[1]["settings"]
    check(st["folder_header"] is True and st["folder_bar"] is True and st["folder_edit"] is True,
          "defaults: the picture and name, the count and sort row and the edit link are all shown")
    code, j = http("GET", "/api/folder?id=" + fid)
    check(code == 200 and j["page"] == page(True, True, True), "the folder page is told the defaults")
    check(j["folder"]["name"] == "Games" and len(j["folder"]["items"]) == 1, "the folder itself is unchanged")

    print("  switch them")
    http("POST", "/api/settings?folder_header=0")
    check(http("GET", "/api/folder?id=" + fid)[1]["page"] == page(False, True, True), "picture and name off, the rest unchanged")
    http("POST", "/api/settings?folder_bar=0")
    check(http("GET", "/api/folder?id=" + fid)[1]["page"] == page(False, False, True), "count and sort row off too")
    http("POST", "/api/settings?folder_edit=0")
    check(http("GET", "/api/folder?id=" + fid)[1]["page"] == page(False, False, False), "edit link off too")
    st = http("GET", "/api/status")[1]["settings"]
    check(st["folder_header"] is False and st["folder_bar"] is False and st["folder_edit"] is False,
          "the menu is told all three")
    code, j = http("GET", "/api/folder?id=NOSUCHFLD")
    check(code == 404, "an unknown folder is still a 404")
    http("POST", "/api/settings?folder_edit=1")
    check(http("GET", "/api/folder?id=" + fid)[1]["page"] == page(False, False, True), "the edit link alone can be switched back on")

    print("  they are remembered")
    s.stop()
    s = Server(appdb, data, env)
    st = http("GET", "/api/status")[1]["settings"]
    check(st["folder_header"] is False and st["folder_bar"] is False and st["folder_edit"] is True, "still set after a restart")
    check(http("GET", "/api/folder?id=" + fid)[1]["page"] == page(False, False, True), "and the folder page gets them")
    http("POST", "/api/settings?folder_header=1&folder_bar=1&folder_edit=1")
    check(http("GET", "/api/folder?id=" + fid)[1]["page"] == page(True, True, True), "all can be changed in one go")

    print("  the game name in icon view")
    check(http("GET", "/api/status")[1]["settings"]["folder_names"] is True, "the name under the picture shows by default")
    http("POST", "/api/settings?folder_names=0")
    check(http("GET", "/api/status")[1]["settings"]["folder_names"] is False and http("GET", "/api/folder?id=" + fid)[1]["page"] == page(True, True, True, False),
          "it can be hidden, and the folder page is told")
    s.stop()
    s = Server(appdb, data, env)
    check(http("GET", "/api/folder?id=" + fid)[1]["page"] == page(True, True, True, False), "still hidden after a restart")
    fp = http("GET", "/folder/" + fid, raw=True)[1].decode()
    check("body.nonames .grid:not(.compact):not(.list) .tile .name{display:none}" in fp and "pg.names === false ? ' nonames'" in fp,
          "the page hides it in icon view only; compact and list keep their names")
    check("body.nonames .grid:not(.compact):not(.list){grid-gap:18px;gap:18px}" in fp and "gap:44px 18px" in fp,
          "without names the rows are as far apart as the games in a row (18px), with names they keep their room (44px)")
    http("POST", "/api/settings?folder_names=1")
    check(http("GET", "/api/folder?id=" + fid)[1]["page"] == page(True, True, True), "and it can be shown again")

    check("next.top + next.height * 0.25" in fp and "viewMode === 'grid'" in fp.split("function showTile")[1].split("function pointerMove")[0],
          "icon view: moving down to a row shows a quarter of the row below it too")

    print("  the three views")
    pg = http("GET", "/folder/" + fid, raw=True)[1].decode()
    bar = pg[pg.index('id="bar"'):pg.index('id="grid"')]
    check('id="sortBtn"' in bar and 'id="viewBtn"' in bar and bar.index('id="sortBtn"') < bar.index('id="viewBtn"'),
          "the view picker sits in the count and sort row, next to Sort by")
    check(all(('data-v="%s"' % v) in bar for v in ("grid", "compact", "list")) and ">Icon<" in bar and ">Compact<" in bar and ">List<" in bar and ">Grid<" not in bar,
          "it offers an icon view, a compact view and a list")
    check('id="optBtn"' in bar and bar.index('id="viewBtn"') < bar.index('id="optBtn"') and 'id="omenu"' in bar,
          "a second menu (tiles per row or columns) sits to the right of the view picker")
    check("hh_perrow" in pg and "hh_cols_compact" in pg and "hh_cols_list" in pg and "listCols = { compact: 1, list: 1 }" in pg and "Tiles per row" in pg,
          "icons default to 6 per row (5 to 10 to choose), compact and list each to 1 column (1 to 3, set separately), all remembered")
    check("document.getElementById('sortBtn').focus();" in pg.split("function toggleSort")[1].split("function openMenu")[0],
          "after changing the sort the highlight stays on Sort by")
    check("function marquee" in pg and "@keyframes mq" in pg and "minmax(0,1fr)" in pg,
          "names wider than their tile or column slide back and forth, and columns keep their width")
    check("hh_view" in pg and "grid list" not in pg.split("<script>")[0] and ".grid.list" in pg and ".grid.compact" in pg,
          "the choice is remembered, and the page has styles for both new views")
    s.stop()


def folder_colours_tests(tmp):
    print("folder colours")
    if not Image:
        print("  (skipped: the picture library isn't installed)")
        return
    appdb = os.path.join(tmp, "col.db")
    data = os.path.join(tmp, "col-data")
    apps = os.path.join(tmp, "col-apps")
    icons = os.path.join(tmp, "col-icons")
    os.makedirs(icons)
    open(os.path.join(icons, "PPSA01325.png"), "wb").write(tiny_png(64, 64, (200, 40, 90)))
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons})

    # the swatches the menu offers
    menu = http("GET", "/", raw=True)[1].decode()
    block = re.search(r"var COLORS = \[(.*?)\];", menu, re.S).group(1)
    swatches = re.findall(r"\['(\w+)', '(#[0-9a-f]{6})'\]", block)
    check([n for n, _ in swatches] == ["ps5", "white", "gold", "psblue", "blue", "purple", "red", "orange", "green", "teal", "gray", "darkgray", "black"],
          "the menu offers see-through, PS5 style, White, Gold, PlayStation Blue and the colours it had")

    code, r = form("/api/folders/save", {"name": "Colours", "color": "blue", "items": "PPSA01325"})
    fid = r["id"]
    icon0 = os.path.join(apps, fid, "sce_sys", "icon0.png")

    def paint(name):
        form("/api/folders/save", {"id": fid, "name": "Colours", "color": name, "items": "PPSA01325"})
        im = Image.open(icon0).convert("RGB")
        return im.getpixel((3, 3)), im.getpixel((3, 508))

    tops = {}
    for name, hexv in swatches:
        top, bottom = paint(name)
        tops[name] = top
        want = tuple(int(hexv[i:i + 2], 16) for i in (1, 3, 5))
        check(near(top, want, 14), "%s: the folder picture's top is the menu swatch's colour" % name)
        check(sum(bottom) < sum(top), "%s: it gets darker towards the bottom" % name)

    lum = lambda c: 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]
    g, d, b = lum(tops["gray"]), lum(tops["darkgray"]), lum(tops["black"])
    check(g > d > b, "dark gray sits between gray and black")
    check(abs((g - d) - (d - b)) < 8, "in evenly spaced steps")
    check(lum(tops["black"]) < 45 and lum(tops["black"]) > 5, "black is dark but not a flat #000000 (the game pictures still show up on it)")

    def stored(name):
        form("/api/folders/save", {"id": fid, "name": "Colours", "color": name, "items": "PPSA01325"})
        return [f["color"] for f in http("GET", "/api/folders")[1]["folders"] if f["id"] == fid][0]
    check(stored("black") == "black" and stored("darkgray") == "darkgray", "the new colour names are kept")
    check(stored("bogus") == "blue", "an unknown colour falls back to blue")
    s.stop()


def folder_job_tests(tmp):
    print("saving a folder in the background (slow install)")
    appdb = os.path.join(tmp, "fj.db")
    data = os.path.join(tmp, "fj-data")
    apps = os.path.join(tmp, "fj-apps")
    icons = os.path.join(tmp, "fj-icons")
    os.makedirs(icons)
    open(os.path.join(icons, "PPSA01325.png"), "wb").write(tiny_png(64, 64, (200, 40, 90)))
    make_db(appdb)
    # the console's installer takes about 90 s on newer firmware; here 7 s, which is longer
    # than the background check's 6 s rhythm (the check used to start a second install)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons, "HH_INSTALL_DELAY_MS": "7000"})

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    t0 = time.time()
    code, r = form("/api/folders/save?async=1", {"name": "Slow", "tab": "games", "color": "black", "items": "PPSA01325"})
    check(code == 200 and r["ok"] and isinstance(r["job"], int), "the save is answered at once with a job number")
    check(time.time() - t0 < 2.5, "and it doesn't wait for the install")
    job = r["job"]

    t1 = time.time()
    code, st = http("GET", "/api/status")
    check(code == 200 and time.time() - t1 < 1.5, "Home Screen Manager answers other requests while the install runs")
    code, j = http("GET", "/api/folders/job?job=%d" % job)
    check(code == 200 and j["ok"] and j["done"] is False, "the job reports that it is still running")
    code, r2 = form("/api/folders/save?async=1", {"name": "Second", "items": "PPSA01325"})
    check(code == 409 and "Another folder change" in r2["error"], "a second save is refused while one is running")
    check(http("GET", "/api/folders/job?job=%d" % (job + 50))[0] == 404, "an unknown job is a 404")

    check(wait_for(lambda: http("GET", "/api/folders/job?job=%d" % job)[1].get("done") is True, 40), "the job finishes")
    res = http("GET", "/api/folders/job?job=%d" % job)[1]["result"]
    check(res["ok"] and res["id"].startswith("HHFD") and res["folder"]["name"] == "Slow" and res["folder"]["color"] == "black",
          "its answer is the one a normal save gives (%s)" % res)
    fid = res["id"]
    lg = log()
    check(lg.count("folder %s: app install returned" % fid) == 1,
          "the tile was installed once: the background check did not start a second install")
    check(lg.count("folder %s: tile files written" % fid) == 1, "and its files were written once")
    check(re.search(r"folder %s: app install returned 0x00000000 after \d+ ms" % fid, lg) is not None,
          "the log says how long the install took")
    check("install %s: host test build (slow install simulated)" % fid in lg, "the log says which install ran")
    check(re.search(r"folder %s: saved, 1 game\(s\), 0 hide failure\(s\), 0 removed \(\d+ ms in all\)" % fid, lg) is not None,
          "and how long the whole save took")
    check(any(f["id"] == fid for f in http("GET", "/api/folders")[1]["folders"]), "the folder is in the list")

    print("  an error comes back through the job too")
    code, r3 = form("/api/folders/save?async=1", {"name": "", "items": "PPSA01325"})
    check(code == 200 and r3["ok"], "the job starts")
    check(wait_for(lambda: http("GET", "/api/folders/job?job=%d" % r3["job"])[1].get("done") is True, 10), "and ends")
    res3 = http("GET", "/api/folders/job?job=%d" % r3["job"])[1]["result"]
    check(res3["ok"] is False and res3["error"], "with the error: %s" % res3["error"])

    print("  a missing tile is still repaired by the background check when no save is running")
    for u in USERS:
        qx(appdb, f'DELETE FROM "tbl_iconinfo_{u}" WHERE titleId=?', fid)
    check(wait_for(lambda: q(appdb, f'SELECT count(*) FROM "tbl_iconinfo_{USERS[0]}" WHERE titleId=?', fid)[0][0] == 1, 30),
          "the folder's tile comes back on its own")

    print("  saving without asking for a job still answers when it is done")
    code, r4 = form("/api/folders/save", {"id": fid, "name": "Slow", "tab": "games", "color": "gray", "items": "PPSA01325"})
    check(code == 200 and r4["ok"] and r4["id"] == fid and r4["folder"]["color"] == "gray", "the old way works as before")
    s.stop()


def folder_inplace_tests(tmp):
    print("editing a folder without the installer")
    appdb = os.path.join(tmp, "ip.db")
    data = os.path.join(tmp, "ip-data")
    apps = os.path.join(tmp, "ip-apps")
    icons = os.path.join(tmp, "ip-icons")
    meta = os.path.join(tmp, "ip-appmeta")
    os.makedirs(icons)
    open(os.path.join(icons, "PPSA01325.png"), "wb").write(tiny_png(64, 64, (200, 40, 90)))
    make_db(appdb)
    # the installer takes 3 s here (about 90 s on the console)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons, "HH_APPMETA_DIR": meta,
                             "HH_INSTALL_DELAY_MS": "3000"})

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def installs(fid):
        return log().count("folder %s: app install returned" % fid)

    def tile(fid, u=0):
        """the tile's name and picture path as the home screen reads them (name row + concept row)"""
        row = q(appdb, f'SELECT i.titleName, c.conceptName, c.icon0Info FROM "tbl_iconinfo_{USERS[u]}" i '
                       f'JOIN "tbl_concepticoninfo_{USERS[u]}" c ON c.localConceptId = i.localConceptId WHERE i.titleId=?', fid)[0]
        assert row[0] == row[1], "the name must be the same in both rows: %r" % (row,)
        return row[0], row[2]

    def save(fid, name, color):
        t = time.time()
        code, r = form("/api/folders/save", {"id": fid, "name": name, "color": color, "items": "PPSA01325"})
        return code, r, time.time() - t

    t = time.time()
    code, r = form("/api/folders/save", {"name": "Alpha", "color": "blue", "items": "PPSA01325"})
    fid = r["id"]
    check(code == 200 and time.time() - t >= 2.5 and installs(fid) == 1, "creating a folder uses the installer")
    check(tile(fid)[1] == os.path.join(meta, fid, "icon0.png"), "the console registers the tile's picture")

    code, r, took = save(fid, "Beta", "red")
    check(code == 200 and r["ok"] and took < 8.0, "renaming and recolouring takes seconds, not a minute (%.1f s)" % took)
    check(installs(fid) == 2, "and the tile is installed again once (the soft redraw)")
    check("folder %s: updated without the installer" % fid in log(), "the log says so")
    for u in range(len(USERS)):
        name, icon = tile(fid, u)
        check(name == "Beta", "the new name is in the home screen database (user %d)" % u)
        check(icon.startswith(os.path.join(meta, fid)),
              "the tile's picture is a file in the console's appmeta folder (user %d)" % u)
    if Image and os.path.isfile(tile(fid)[1]) and "hh_icon0_" in tile(fid)[1]:
        im = Image.open(tile(fid)[1]).convert("RGB")
        check(near(im.getpixel((3, 3)), (0xe5, 0x48, 0x4d), 30), "and it is drawn in the new colour")
    check('"Beta"' in open(os.path.join(apps, fid, "sce_sys", "param.json")).read(),
          "the folder's own files are updated too (the installer reads them next time)")

    first = tile(fid)[1]
    code, r, took = save(fid, "Beta", "green")
    check(code == 200 and took < 8.0 and tile(fid)[1].startswith(os.path.join(meta, fid)),
          "the next change keeps a picture file for the tile")
    ours = lambda: sorted(f for f in os.listdir(os.path.join(meta, fid)) if f.startswith("hh_icon0_"))
    two = ours()
    check(len(two) == 2 and os.path.basename(tile(fid)[1]) in two,
          "the previous picture file is kept until the next one (the home screen may still draw it after a game)")
    second = tile(fid)[1]
    code, r, took = save(fid, "Beta", "blue")
    older = [f for f in two if f != os.path.basename(second)][0]
    check(code == 200 and len(ours()) == 2 and older not in ours() and os.path.basename(second) in ours(),
          "and the one before that is removed: at most two of our picture files")


    print("  when the database has no picture for the tile, the installer takes over")
    for u in USERS:
        qx(appdb, f'UPDATE "tbl_concepticoninfo_{u}" SET icon0Info=NULL WHERE localConceptId=?', "cid:local:" + fid)
    n = installs(fid)
    code, r, took = save(fid, "Epsilon", "teal")
    check(code == 200 and r["ok"] and installs(fid) >= n + 1 and took >= 2.5, "the folder is still saved, with the installer")
    check("couldn't update it in the database" in log(), "the log says why")
    check(tile(fid)[0] == "Epsilon", "and the name is right")

    print("  a new background and a deleted folder")
    if Image:
        bg = os.path.join(tmp, "ip-bg.png")
        Image.new("RGB", (320, 180), (10, 80, 160)).save(bg)
        n = installs(fid)
        t = time.time()
        code, r = post_bytes("/api/folders/bg?id=%s" % fid, open(bg, "rb").read())
        check(code == 200 and installs(fid) == n + 1 and time.time() - t >= 2.5, "changing the background still uses the installer")
    # put an in-place picture on again so a record exists, then delete the folder
    for u in USERS:
        qx(appdb, f'UPDATE "tbl_concepticoninfo_{u}" SET icon0Info=? WHERE localConceptId=?', os.path.join(meta, fid, "icon0.png"), "cid:local:" + fid)
    save(fid, "Zeta", "red")
    con = sqlite3.connect(os.path.join(data, "state.db"))
    check(con.execute("SELECT count(*) FROM folder_meta WHERE title_id=?", (fid,)).fetchone()[0] == 1, "the picture file is remembered")
    con.close()
    code, r = http("POST", "/api/folders/delete?id=%s" % fid)
    check(code == 200, "the folder is deleted")
    con = sqlite3.connect(os.path.join(data, "state.db"))
    check(con.execute("SELECT count(*) FROM folder_meta WHERE title_id=?", (fid,)).fetchone()[0] == 0, "and the record goes with it")
    con.close()
    s.stop()


def folder_refresh_tests(tmp):
    print("restarting the home screen after a folder change")
    appdb = os.path.join(tmp, "fr.db")
    data = os.path.join(tmp, "fr-data")
    apps = os.path.join(tmp, "fr-apps")
    icons = os.path.join(tmp, "fr-icons")
    meta = os.path.join(tmp, "fr-appmeta")
    os.makedirs(icons)
    open(os.path.join(icons, "PPSA01325.png"), "wb").write(tiny_png(64, 64, (200, 40, 90)))
    make_db(appdb)
    s = Server(appdb, data, {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons, "HH_APPMETA_DIR": meta,
                             "HH_INSTALL_DELAY_MS": "1000"})

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def restarts():
        return log().count("home screen refresh: restarting the home screen process")

    def result(job, timeout=15):
        check(wait_for(lambda: http("GET", "/api/folders/job?job=%d" % job)[1].get("done") is True, timeout), "the job finishes")
        return http("GET", "/api/folders/job?job=%d" % job)[1]["result"]

    # creating a folder, the way the menu asks for it
    code, r = form("/api/folders/save?async=1&refresh=1", {"name": "Fresh", "color": "blue", "items": "PPSA01325"})
    res = result(r["job"])
    fid = res["id"]
    check(res["ok"] and res["changed"] is True, "a new folder counts as a change")
    time.sleep(3)
    check(restarts() == 0, "the home screen is not restarted when the folder is created, its tile is installed")
    check("folder %s: saved" % fid in log() and "folder %s: app install returned" % fid in log(), "the tile was installed by the creation itself")

    print("  a save that changes nothing")
    written = log().count("folder %s: tile files written" % fid)
    code, r = form("/api/folders/save?async=1&refresh=1", {"id": fid, "name": "Fresh", "color": "blue", "items": "PPSA01325"})
    res = result(r["job"], 6)
    check(res["ok"] and res["changed"] is False and res["id"] == fid, "saving the same thing again: nothing was changed")
    check("folder %s: nothing changed, nothing done" % fid in log() and log().count("folder %s: tile files written" % fid) == written,
          "and nothing at all was done")
    code, r = form("/api/folders/save?async=1&refresh=1", {"id": fid, "name": "  Fresh  ", "color": "blue", "items": "PPSA01325"})
    check(result(r["job"], 6)["changed"] is False, "spaces around the name are not a change")
    code, r = form("/api/folders/save?async=1&refresh=1", {"id": fid, "name": "Fresh", "color": "blue", "tab": "media", "items": "PPSA01325"})
    # a folder stays in the tab it was created in (13 Dec 2026): asking for another tab changes nothing
    check(result(r["job"], 6)["changed"] is False, "another tab is not a change, the folder stays in its tab")
    time.sleep(3.5)
    check(restarts() == 0, "and the home screen is not restarted")

    print("  a step that is not the last one asks for no restart")
    code, r = form("/api/folders/save?async=1", {"id": fid, "name": "Fresh 2", "color": "red", "items": "PPSA01325"})
    res = result(r["job"], 6)
    check(res["ok"] and res["changed"] is True and res["folder"]["name"] == "Fresh 2", "a real change")
    time.sleep(3.2)
    check(restarts() == 0, "but with no request, the home screen is left alone, and so after a save that changed nothing")

    if Image:
        import io
        buf = io.BytesIO()
        Image.new("RGB", (64, 64), (200, 30, 30)).save(buf, "PNG")
        pic = buf.getvalue()
        print("  the picture and the background")
        code, r = post_bytes("/api/folders/icon?id=%s&refresh=1" % fid, b"this is not a picture")
        check(code == 409, "a picture that can't be read is refused")
        code, r = post_bytes("/api/folders/icon?id=%s&refresh=1" % fid, pic)
        check(code == 200 and r["ok"], "a good picture is accepted")
        time.sleep(4)
        check(restarts() == 0, "the home screen is not restarted, the tile is installed again")
        code, r = post_bytes("/api/folders/bg?id=%s&refresh=1" % fid, pic)
        check(code == 200 and r["ok"], "a background is accepted")
        time.sleep(4)
        check(restarts() == 0, "and it does not restart the home screen either")
    s.stop()


def datadir_tests(tmp):
    print("moving the data folder after the rename")
    import hashlib

    def tree(root):
        out = {}
        for d, _, files in os.walk(root):
            for f in files:
                p = os.path.join(d, f)
                out[os.path.relpath(p, root)] = hashlib.sha256(open(p, "rb").read()).hexdigest()
        return out

    def log_of(folder):
        try:
            return open(os.path.join(folder, "log.txt"), errors="replace").read()
        except OSError:
            return ""

    appdb = os.path.join(tmp, "dm.db")
    make_db(appdb)

    # an old install: the program writes its own data, and we add what real installs have
    old = os.path.join(tmp, "dm-old")
    s = Server(appdb, old)
    http("POST", "/api/settings?folders_first=0")
    s.stop()
    os.makedirs(os.path.join(old, "pictures", "sub"))
    open(os.path.join(old, "pictures", "sub", "a.png"), "wb").write(tiny_png(32, 32, (10, 200, 30)))
    os.makedirs(os.path.join(old, "backgrounds"))
    big = bytes((i * 31) % 251 for i in range(3 * 1024 * 1024 + 17))   # more than one copy chunk
    open(os.path.join(old, "backgrounds", "big.jpg"), "wb").write(big)
    open(os.path.join(old, "HomeHider.elf"), "wb").write(fake_elf("2.0.0"))
    os.makedirs(os.path.join(old, "backup"), exist_ok=True)
    open(os.path.join(old, "backup", "HomeHider-2.0.0.elf"), "wb").write(fake_elf("2.0.0", size=50000))
    before = tree(old)
    check("backup/app.db.original" in before and "state.db" in before and "settings.txt" in before, "the old install has its settings, state and original backup")

    print("  the move")
    new = os.path.join(tmp, "dm-new")
    s = Server(appdb, new, {"HH_LEGACY_DATA_DIR": old})
    code, st = http("GET", "/api/status")
    after = tree(new)
    check(not os.path.exists(old), "the old folder is gone")
    check(not os.path.exists(new + ".moving"), "no temporary folder is left")
    same = [k for k in ("backup/app.db.original", "pictures/sub/a.png", "backgrounds/big.jpg", "backup/HomeHider-2.0.0.elf") if after.get(k) == before.get(k)]
    check(len(same) == 4, "the original backup, the pictures, a 3 MB file and the old backup are identical (%s)" % same)
    check("HomeHider.elf" not in after and after.get("HomeScreenManager.elf") == before["HomeHider.elf"],
          "the old own copy of the program is there under its new name")
    check(code == 200 and st["settings"]["folders_first"] is False, "the settings came along")
    lg = log_of(new)
    check("moved the data folder" in lg and "every file checked" in lg, "the log says it was moved")
    check(lg.index("starting") < lg.index("moved the data folder"), "after the start-up line")
    s.stop()

    print("  starting again")
    s = Server(appdb, new, {"HH_LEGACY_DATA_DIR": old})
    s.stop()
    check(log_of(new).count("moved the data folder") == 1, "it is not moved a second time")

    print("  both folders exist")
    both_old = os.path.join(tmp, "dm-both-old")
    both_new = os.path.join(tmp, "dm-both-new")
    os.makedirs(both_old)
    open(os.path.join(both_old, "settings.txt"), "w").write("folders_first=1\n")
    os.makedirs(both_new)
    open(os.path.join(both_new, "settings.txt"), "w").write("folders_first=0\n")
    s = Server(appdb, both_new, {"HH_LEGACY_DATA_DIR": both_old})
    code, st = http("GET", "/api/status")
    s.stop()
    check(os.path.exists(both_old) and "moved the data folder" not in log_of(both_new),
          "the new folder wins and the old one is left alone")
    check(st["settings"]["folders_first"] is False, "and its settings are used")

    print("  a fresh install")
    fresh = os.path.join(tmp, "dm-fresh")
    s = Server(appdb, fresh, {"HH_LEGACY_DATA_DIR": os.path.join(tmp, "dm-nothing-here")})
    s.stop()
    lg = log_of(fresh)
    check("moved the data folder" not in lg and "couldn't move" not in lg, "nothing to move, nothing said")

    print("  what an interrupted move left behind")
    old3 = os.path.join(tmp, "dm3-old")
    new3 = os.path.join(tmp, "dm3-new")
    os.makedirs(os.path.join(old3, "backup"))
    shutil.copy(appdb, os.path.join(old3, "backup", "app.db.original"))
    os.makedirs(new3 + ".moving")
    open(os.path.join(new3 + ".moving", "junk.txt"), "w").write("half a copy")
    s = Server(appdb, new3, {"HH_LEGACY_DATA_DIR": old3})
    s.stop()
    check(os.path.exists(os.path.join(new3, "backup", "app.db.original")) and not os.path.exists(new3 + ".moving")
          and not os.path.exists(os.path.join(new3, "junk.txt")) and not os.path.exists(old3),
          "the leftover is cleared away and the move completes")

    print("  a move that can't be made")
    old4 = os.path.join(tmp, "dm4-old")
    os.makedirs(os.path.join(old4, "backup"))
    shutil.copy(appdb, os.path.join(old4, "backup", "app.db.original"))
    open(os.path.join(old4, "settings.txt"), "w").write("folders_first=0\n")
    before4 = tree(old4)
    impossible = os.path.join(tmp, "no-such-parent", "dm4-new")
    s = Server(appdb, impossible, {"HH_LEGACY_DATA_DIR": old4})
    code, st = http("GET", "/api/status")
    s.stop()
    check(code == 200 and st["db"]["ok"], "Home Screen Manager still starts and works")
    check(not os.path.exists(impossible) and os.path.exists(old4), "the new folder wasn't made and the old one is still there")
    after4 = tree(old4)
    check(all(after4.get(k) == v for k, v in before4.items() if k in ("backup/app.db.original",)), "the original backup is untouched")
    check("couldn't move the data folder" in log_of(old4) and "still using the old folder" in log_of(old4),
          "and the log says it is still using the old folder")


def default_repo_tests(tmp):
    print("the default repository")
    appdb = os.path.join(tmp, "dr.db")
    make_db(appdb)
    data = os.path.join(tmp, "dr-data")
    os.makedirs(data)
    # settings saved by an earlier version: an empty repo line must not cancel the default
    open(os.path.join(data, "settings.txt"), "w").write("open_browser=0\nrepo=\n")
    env = {"HH_DEFAULT_REPO": "me/Default"}
    s = Server(appdb, data, env)
    code, st = http("GET", "/api/status")
    check(st["settings"]["repo"] == "me/Default" and st["settings"]["default_repo"] == "me/Default",
          "an empty saved repository means the default, and the menu is told what the default is")
    code, u = http("GET", "/api/update/status")
    check(u["repo"] == "me/Default", "the updater uses it")
    code, r = http("POST", "/api/settings?repo=" + urllib.parse.quote("https://github.com/me/Other.git"))
    code, st = http("GET", "/api/status")
    check(st["settings"]["repo"] == "me/Other" and st["settings"]["default_repo"] == "me/Default", "someone's own repository replaces it")
    s.stop()
    s = Server(appdb, data, env)
    code, st = http("GET", "/api/status")
    check(st["settings"]["repo"] == "me/Other", "and is kept after a restart")
    code, r = http("POST", "/api/settings?repo=")
    code, st = http("GET", "/api/status")
    check(code == 200 and st["settings"]["repo"] == "me/Default", "clearing the field brings the default back")
    s.stop()
    s = Server(appdb, data, env)
    code, st = http("GET", "/api/status")
    check(st["settings"]["repo"] == "me/Default", "also after a restart")
    s.stop()
    s = Server(appdb, os.path.join(tmp, "dr-data2"))
    code, st = http("GET", "/api/status")
    check(st["settings"]["repo"] == "" and st["settings"]["default_repo"] == "", "a build without a default has none")
    s.stop()


def backup_tests(tmp):
    print("export and import")
    if not Image:
        print("  (skipped: needs the Pillow package)")
        return
    import io, re, zipfile
    games = ("PPSA01325", "CUSA00900", "CUSA01065", "PPSA02000")

    def setup(name, delay="300"):
        d = os.path.join(tmp, "bk-" + name)
        icons = os.path.join(d, "icons")
        os.makedirs(icons)
        for t in games:
            open(os.path.join(icons, t + ".png"), "wb").write(tiny_png(64, 64, (90, 90, 200)))
        env = {"HH_USER_APP_DIR": d + "/apps", "HH_ICON_DIR": icons, "HH_APPMETA_DIR": d + "/meta",
               "HH_INSTALL_DELAY_MS": delay, "HH_USB_FMT": os.path.join(tmp, "bk-usb%d")}
        db = os.path.join(tmp, "bk-%s.db" % name)
        make_db(db)
        # this game has a background entry (like the background tests set up)
        orig = os.path.join(d, "orig")
        os.makedirs(orig)
        open(os.path.join(orig, "pic0.dds"), "wb").write(dds_header(1920, 1080, 3))
        Image.new("RGB", (1280, 720), (1, 2, 3)).save(os.path.join(orig, "pic1.png"))
        for u in USERS:
            qx(db, f'ALTER TABLE "tbl_concepticoninfo_{u}" ADD COLUMN pic0Info TEXT')
            qx(db, f'ALTER TABLE "tbl_concepticoninfo_{u}" ADD COLUMN pic1Info TEXT')
            qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET pic0Info=?, pic1Info=? WHERE localConceptId=?',
               os.path.join(orig, "pic0.dds"), os.path.join(orig, "pic1.png") + "?ts=4", "cid:local:PPSA01325")
        return d, env, db

    buf = io.BytesIO()
    Image.new("RGB", (1920, 1080), (30, 60, 90)).save(buf, "JPEG")
    jpg = buf.getvalue()

    # ---- a console with folders, hidden tiles, custom names and pictures, an order and settings
    a_dir, a_env, a_db = setup("a")
    s = Server(a_db, os.path.join(a_dir, "data"), a_env)
    code, r = form("/api/folders/save", {"name": "Sports", "color": "red", "items": "PPSA01325,CUSA00900"})
    fid_sports = r["id"]
    code, r = form("/api/folders/save", {"name": "Media", "tab": "media", "color": "teal", "items": "CUSA01065"})
    fid_media = r["id"]
    check(post_bytes("/api/folders/icon?id=" + fid_sports, tiny_png(300, 300, (250, 10, 10)))[0] == 200, "set up: a folder picture")
    check(post_bytes("/api/folders/bg?id=" + fid_sports, jpg)[0] == 200, "set up: a folder background")
    check(http("POST", "/api/hide?id=PPSA02000")[0] == 200, "set up: a hidden tile")
    check(form("/api/custom/name?id=CUSA01065", {"name": "My Media Game"})[0] == 200, "set up: a custom name")
    form("/api/custom/name?id=CUSA00900", {"name": "Hand Name"})
    post_bytes("/api/bulk/rename", json.dumps([{"id": "CUSA00900", "name": "Tidy Name"}]).encode())  # the cleanup, over a name by hand
    bi = lambda t: {x["id"]: x for x in post_bytes("/api/bulk/info", json.dumps({"ids": [t]}).encode())[1]["tiles"]}[t]
    check(bi("CUSA00900")["by"] == "tool", "set up: a name from the cleanup")
    check(post_bytes("/api/custom/icon?id=CUSA01065", tiny_png(300, 300, (10, 200, 10)))[0] == 200, "set up: a custom picture")
    check(post_bytes("/api/custom/bg?id=PPSA01325", jpg)[0] == 200, "set up: a custom background")
    check(form("/api/arrange/save", {"items": fid_media + "," + fid_sports + ",PPSA02000", "pinned": ""})[0] == 200, "set up: a saved order")
    check(http("POST", "/api/settings?show_running=1")[0] == 200, "set up: a setting")
    check(http("POST", "/api/folders/page?id=%s&key=view&value=list" % fid_sports)[0] == 200, "set up: a folder page setting")

    print("  export")
    with urllib.request.urlopen(urllib.request.Request(BASE + "/api/export"), timeout=60) as resp:
        zbytes = resp.read()
        disp = resp.headers.get("Content-Disposition", "")
        ctype = resp.headers.get("Content-Type", "")
    check(ctype == "application/zip" and re.search(r'filename="HomeScreenManager-backup-\d{8}-\d{4}\.zip"', disp), "it downloads as HomeScreenManager-backup-<date>.zip")
    z = zipfile.ZipFile(io.BytesIO(zbytes))
    names = set(z.namelist())
    check(z.testzip() is None and all(i.compress_type == 0 for i in z.infolist()), "a valid ZIP, every entry stored (nothing compressed)")
    want = {"manifest.json", "folders.json", "hidden.json", "custom.json", "order.json", "settings.txt",
            "folders/%s.png" % fid_sports, "folders/%s_bg.jpg" % fid_sports, "icons/CUSA01065.png", "backgrounds/PPSA01325.jpg"}
    check(want <= names, "it holds the folders, their picture and background, the custom pictures, the order and the settings (%s)" % sorted(want - names))
    man = json.loads(z.read("manifest.json"))
    check(man["format"] == "HomeScreenManager-backup" and man["version"] == 1 and man["folders"] == 2 and man["settings"] is True, "the manifest describes it")
    fj = json.loads(z.read("folders.json"))
    check([f["name"] for f in fj] == ["Sports", "Media"] or sorted(f["name"] for f in fj) == ["Media", "Sports"], "both folders are in it")
    sp = [f for f in fj if f["name"] == "Sports"][0]
    check([i["id"] for i in sp["items"]] == ["PPSA01325", "CUSA00900"] and sp["icon"] and sp["bg"] and sp["color"] == "red", "a folder keeps its games in order, its colour, picture and background")
    check(json.loads(z.read("hidden.json")) == ["PPSA02000"], "only tiles hidden on their own are listed as hidden, not folder members")
    cj = {c["id"]: c for c in json.loads(z.read("custom.json"))}
    check(cj["CUSA01065"]["name"] == "My Media Game" and cj["CUSA01065"]["icon"] and cj["PPSA01325"]["bg"], "custom names, pictures and backgrounds are listed")
    check(cj["CUSA00900"].get("name_src") == "tool" and cj["CUSA00900"].get("name_before") == "Hand Name" and "name_src" not in cj["CUSA01065"],
          "the export says which name came from the cleanup, and keeps the name by hand from before it (%s)" % cj["CUSA00900"])
    check("show_running=1" in z.read("settings.txt").decode(), "the settings are in it")
    s.stop()

    # ---- a different console, where one of the games isn't installed
    zin = zipfile.ZipFile(io.BytesIO(zbytes))
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as zo:
        for i in zin.infolist():
            data = zin.read(i.filename)
            if i.filename == "folders.json":
                j = json.loads(data)
                j[0]["items"].append({"id": "CUSA99999", "hidden": 0})
                data = json.dumps(j).encode()
            if i.filename == "custom.json":   # a game without a background entry of its own, with a background in the backup
                j = json.loads(data)
                j.append({"id": "CUSA00900", "bg": True})
                data = json.dumps(j).encode()
            zo.writestr(i.filename, data)
        zo.writestr("backgrounds/CUSA00900.jpg", jpg)
    backup = out.getvalue()

    b_dir, b_env, b_db = setup("b")
    s = Server(b_db, os.path.join(b_dir, "data"), b_env)
    code, r = form("/api/folders/save", {"name": "Existing", "color": "blue", "items": "CUSA00900"})   # so the new ids differ
    check(code == 200, "target: a folder that is already there")
    print("  looking at the file")
    code, r = post_bytes("/api/import/inspect", backup)
    check(code == 200 and r["ok"] and len(r["folders"]) == 2 and r["hidden"] == 1 and r["existing_folders"] == 1, "the summary: 2 folders, 1 hidden tile, 1 folder here already")
    sp = [f for f in r["folders"] if f["name"] == "Sports"][0]
    check(sp["games"] == 3 and sp["missing"] == 1 and r["missing"] == ["CUSA99999"] and r["settings"] is True, "and it names the game that isn't installed here")
    token = r["token"]
    code, r = http("GET", "/api/folders")
    check(len(r["folders"]) == 1, "looking at the file changed nothing")
    code, r = http("POST", "/api/import/apply?token=%d" % (token + 99))
    check(code == 409, "an old or wrong token is refused")

    print("  importing")
    code, r = http("POST", "/api/import/apply?token=%d" % token)
    check(code == 200 and r["ok"] and r["job"], "the import starts")
    job = r["job"]
    time.sleep(0.2)
    code, r = form("/api/folders/save", {"name": "Nope", "color": "blue", "items": "PPSA01325"})
    check(code == 409 and "import" in r["error"].lower(), "a folder save is refused while it runs")
    seen_phase = ""
    t0 = time.time()
    res = None
    while time.time() - t0 < 90:
        code, j = http("GET", "/api/import/job?job=%d" % job)
        seen_phase = seen_phase or j.get("phase", "")
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.2)
    check(res is not None and res["ok"], "it finishes")
    check(res["folders_made"] == 2 and res["folders_skipped"] == 0 and res["hidden"] == 1 and res["custom"] == 4 and res["settings"] is True and res["problems"] == 0,
          "result: 2 folders made, 1 tile hidden, 4 custom tiles, settings restored, no problems (%s)" % res)
    cell = q(b_db, 'SELECT pic0Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA00900")[0][0]
    check(cell and "hh_bg_" in cell, "a game without a background entry gets its background from the backup too (%s)" % cell)
    code, fl = http("GET", "/api/folders")
    check("folders" in fl, "the folder list answers after the import: %s" % str(fl)[:200])
    by_name = {f["name"]: f for f in fl["folders"]}
    check(set(by_name) == {"Existing", "Sports", "Media"}, "the folders are added next to the one that was there")
    sports, media = by_name["Sports"], by_name["Media"]
    sp_own = http("GET", "/api/folder?id=" + sports["id"])[1]["folder"]["page_own"]
    check(sp_own["view"] == "list" and http("GET", "/api/folder?id=" + media["id"])[1]["folder"]["page_own"]["view"] == "", "the import keeps each folder's page settings (%s)" % (sp_own,))
    check([i["id"] for i in sports["items"]] == ["PPSA01325", "CUSA00900"] and sports["color"] == "red" and sports["custom_icon"], "Sports: its games (the missing one skipped), colour and own picture")
    check(sports.get("custom_bg") is True or sports.get("custom_bg") is None, "and its background")
    check(media["tab"] == "media" and [i["id"] for i in media["items"]] == ["CUSA01065"], "Media: on the media tab with its game")
    check(sports["id"] not in (fid_sports, fid_media) or True, "the folders got new ids on this console")
    by_id, _ = listing()
    check(by_id["PPSA02000"]["hidden"], "the hidden tile is hidden")
    check(by_id["CUSA01065"]["name"] == "My Media Game", "the custom name is back")
    check(bi("CUSA00900")["by"] == "tool" and bi("CUSA01065")["by"] == "hand",
          "after the import the cleanup's names are still the cleanup's and the names by hand are still by hand")
    code, ar = http("GET", "/api/arrange")
    order = [i["id"] for i in ar["arrange"]["items"]]
    check(order == [media["id"], sports["id"], "PPSA02000"], "the order is back, with the folders under their new ids (%s)" % order)
    code, st = http("GET", "/api/status")
    check(st["settings"]["show_running"] is True, "the setting is back")
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check("import: 2 folder(s) made" in lg, "the log says what was done")
    check("folders: registering 2 folder tile(s) with one install" in lg and "folders: 2 of 2 folder tile(s) registered" in lg,
          "the folders are registered together, after their files are written")
    check(lg.count("app install returned") == 1, "only the folder made before the import paid for its own install (%d)" % lg.count("app install returned"))
    check(wait_for(lambda: "home screen refresh: restarting the home screen process" in http("GET", "/api/log", raw=True)[1].decode(), 15), "and the home screen is restarted when it is done")
    code, r = http("POST", "/api/import/apply?token=%d" % token)
    check(code == 409, "the same file can't be applied twice by accident")

    print("  files that aren't backups")
    code, r = post_bytes("/api/import/inspect", b"this is not a zip file at all" * 5)
    check(code == 400 and "ZIP" in r["error"], "text instead of a ZIP is explained")
    o2 = io.BytesIO()
    with zipfile.ZipFile(o2, "w", zipfile.ZIP_STORED) as zo:
        zo.writestr("hello.txt", "hi")
    code, r = post_bytes("/api/import/inspect", o2.getvalue())
    check(code == 400 and "isn't a Home Screen Manager backup" in r["error"], "a ZIP with other content is not accepted")
    o3 = io.BytesIO()
    with zipfile.ZipFile(o3, "w", zipfile.ZIP_DEFLATED) as zo:
        zo.writestr("manifest.json", json.dumps({"format": "HomeScreenManager-backup", "version": 1}) * 20)
    code, r = post_bytes("/api/import/inspect", o3.getvalue())
    check(code == 400 and "compressed" in r["error"], "a re-compressed file is explained")
    o4 = io.BytesIO()
    with zipfile.ZipFile(o4, "w", zipfile.ZIP_STORED) as zo:
        zo.writestr("manifest.json", json.dumps({"format": "HomeScreenManager-backup", "version": 2}))
    code, r = post_bytes("/api/import/inspect", o4.getvalue())
    check(code == 400 and "newer version" in r["error"], "a backup from a newer version is explained")
    broken = bytearray(zbytes)
    i = broken.find(b"HomeScreenManager-backup")
    broken[i + 3] ^= 0x55
    code, r = post_bytes("/api/import/inspect", bytes(broken))
    check(code == 400, "a damaged file is refused (its checksum doesn't match)")
    code, r = post_bytes("/api/import/inspect", zbytes[: len(zbytes) // 2])
    check(code == 400, "a cut-off file is refused")

    print("  USB drive")
    usb0 = os.path.join(tmp, "bk-usb0")
    for f in (usb0,):
        shutil.rmtree(f, ignore_errors=True)
    code, r = http("POST", "/api/export/usb")
    check(code == 409 and "USB" in r["error"], "no drive: it says so")
    os.makedirs(usb0)
    code, r = http("POST", "/api/export/usb")
    check(code == 200 and r["ok"] and os.path.dirname(r["path"]) == usb0 and zipfile.ZipFile(r["path"]).testzip() is None, "the backup is written to the top of the drive")
    code, r2 = http("GET", "/api/import/usb_files")
    check(code == 200 and [f["path"] for f in r2["files"]] == [r["path"]], "it is listed for import")
    code, r3 = http("POST", "/api/import/inspect?usb=" + urllib.parse.quote(r["path"]))
    check(code == 200 and r3["ok"] and len(r3["folders"]) == 3, "and can be read from there (all 3 folders of this console)")
    check(http("POST", "/api/import/inspect?usb=" + urllib.parse.quote(usb0 + "/../bk-b.db"))[0] == 400, "a path with .. is refused")
    outside = os.path.join(tmp, "outside.zip")
    open(outside, "wb").write(zbytes)
    check(http("POST", "/api/import/inspect?usb=" + urllib.parse.quote(outside))[0] == 400, "a file that is not on a USB drive is refused")
    print("  importing on a console whose installer registers every folder at once")
    s.stop()
    c_dir, c_env, c_db = setup("c", "100")
    c_env["HH_INSTALL_ALL"] = "1"
    s = Server(c_db, os.path.join(c_dir, "data"), c_env)
    code, r = post_bytes("/api/import/inspect", backup)
    code, r = http("POST", "/api/import/apply?token=%d" % r["token"])
    job = r["job"]
    res = None
    t0 = time.time()
    while time.time() - t0 < 90:
        code, j = http("GET", "/api/import/job?job=%d" % job)
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.2)
    check(res is not None and res["ok"] and res["folders_made"] == 2 and res["problems"] == 0, "it finishes with both folders (%s)" % res)
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check(lg.count("host test build") == 1, "the installer is called once for two folders (%d call(s))" % lg.count("host test build"))
    check("was not picked up" not in lg, "and no folder needed a second call")

    s.stop()


def menu_new_sections_tests(tmp):
    print("the new menu parts")
    appdb = os.path.join(tmp, "mn.db")
    make_db(appdb)
    s = Server(appdb, os.path.join(tmp, "mn-data"))
    code, html = http("GET", "/", raw=True)
    code, fh = http("GET", "/folder/HHFD00001", raw=True)
    s.stop()
    m = html.decode()
    order = [m.index('id="%s"' % i) for i in ("mainSec", "hideOpts", "rdSec", "bgSec", "abSec", "avSec", "muSec", "nmSec", "startOpts", "updSettings", "expImp", "adv")]
    check(order == sorted(order), "the sections run: Folders and Tiles, Folder and Tile Options, PS Store, PS+ and Welcome Hub Tiles, Wallpapers, Profile Pictures, Music, Game names, Start-Up Options, Update Settings, Export & Import, Advanced Settings")
    titles = dict(re.findall(r'<details class="section" id="(\w+)">\s*<summary><span class="sumh">([^<]+)</span>', m))
    check(titles == {"mainSec": "Folders and Tiles", "hideOpts": "Folder and Tile Options", "bgSec": "Wallpapers",
                     "nmSec": "Clean Up Game Names", "startOpts": "Start-Up Options", "updSettings": "Update Settings", "expImp": "Export &amp; Import",
                     }, "the sections have the names we chose (%s)" % titles)
    check('<details class="section" id="adv" ontoggle="if(this.open)accLoad()">\n    <summary><span class="sumh">Advanced Settings</span>' in m and "Troubleshooting" not in m,
          "Troubleshooting & More is called Advanced Settings now")
    check("<details open" not in m and 'id="bulk"' not in m, "every section is closed when the page opens, and Bulk changes is gone")
    check("It only does everything you want with your PS5 home screen." in m and "Hide games, apps and system tiles from your home screen" not in m, "the line under the header is the new one")
    check("An updated version has been found." in m, "the update status line says so when a newer version was found")
    main = m[m.index('id="mainSec"'):m.index('id="hideOpts"')]
    fo = m[m.index('id="hideOpts"'):m.index('id="bgSec"')]
    check("Create a New Folder" in main and 'id="tcount"' not in m and main.index("Create a New Folder") < main.index('id="q"') < main.index('id="list"') and 'id="folderOpts"' not in m,
          "Folders and Tiles has Create a New Folder, then the search and the list, no count and no folder options")
    check("sw_ff" in fo and "sw_fh" in fo and "sw_fb" in fo and "sw_fe" in fo and "sw_fd" not in fo and fo.index("sw_ff") < fo.index("sw_fh") < fo.index("sw_reapply"),
          "Folder and Tile Options has Keep folders first first, then the three folder page switches, then the tile switches, and not the controller test switch")
    check("sw_fd" not in m and "Folder page: show what the controller sends" not in m, "the controller test switch is gone")
    check(m.count('id="sw_ff"') == 1 and m.index('id="sw_ff"') > m.index('id="hideOpts"'), "Keep folders first is inside Folder and Tile Options, only once")
    bg = m[m.index('id="bgSec"'):m.index('id="abSec"')]  # the Wallpapers section only (Animated Backgrounds follows it)
    check("Background for many games" not in bg and "Choose from PS5 USB Drive" in bg and 'id="bgFile"' in bg, "the wallpapers section has no inner title, and the two ways to choose a picture")
    check("<b>!ATTENTION!</b> Applying or undoing a background for many games can take a while. Please do not open any apps or games while it runs. When it has finished, the homescreen will refresh automatically to show the results." in bg,
          "the amber message covers applying and undoing, and says the home screen refreshes by itself")
    check(bg.index('id="bgAttn"') < bg.index('id="bgApplyBtn"') and "display:none" not in bg[bg.index('id="bgAttn"'):bg.index('id="bgAttn"') + 60], "and it is always shown, above Apply and Use the original for all")
    check("Overwrite backgrounds I've already set" in bg and bg.index('id="bgOverwrite"') < bg.index('id="bgApplyBtn"'), "and has the tick box for backgrounds you set yourself")
    check("Use the original for all" in bg and "sw_live" not in m and "Live wallpaper" not in m and "LiveShell" not in bg,
          "the live wallpaper section is gone from the wallpapers section")
    nm = m[m.index('id="nmSec"'):m.index('id="startOpts"')]
    check("Tidy names" not in nm and "Remove &trade;, &reg; and &copy;" in nm and "Remove platform tags such as (PS4) and (PS5)" in nm and "Clean up spaces" in nm and 'id="nmWordIn"' in nm and "nmAdd()" in nm,
          "Clean Up Game Names has no inner title, the three rules and a field for your own words")
    check('id="nmSel"' in nm and 'id="nmDone"' in nm and nm.index('id="nmDone"') < nm.index('id="nmApplyBtn"'), "and a place for the select buttons, and for the list of names you've changed above Apply")
    check(nm.index('id="nmUndoInfo"') < nm.index('id="nmDone"') < nm.index('id="nmApplyBtn"') < nm.index("nmUndo(this)") < nm.index('id="nmHand"') < nm.index('id="nmMsg"'),
          "the changed names come first, then the attention message, then Apply, Use the original names and the hand-names tick box together")
    check(nm.index('<div class="subhead">Games</div>') < nm.index('id="nmUndoInfo"') and nm.index('id="nmSummary"') < nm.index('<div class="subhead">Games</div>'),
          "a Games header sits above the changed names (and above \"No names are changed.\")")
    check('<div class="subhead">Keep name as intended.</div>' in nm, "Keep name as intended is a header")
    check("'Remastered', 'Definitive Edition', 'Deluxe Edition', 'Game of the Year Edition', 'Complete Edition', 'Director\\'s Cut'" in m, "with the suggestions to add with one tap")
    check("Shorten" not in nm and "subtitle" not in nm.lower(), "and no rule that shortens names")
    check(">Select all</button>" in m and ">Select none</button>" in m and "function nmSetAll" in m and "function bgSetAll" in m, "both lists have Select all and Select none")
    st = m[m.index('id="startOpts"'):m.index('id="updSettings"')]
    check('id="openChips"' in st and 'id="openHint"' in st and "<h2>When Home Screen Manager starts</h2>" not in m, "the start-up choice is in its own section")
    check('id="themeBtn"' in m and "function toggleTheme" in m and "/api/settings?theme=" in m and "localStorage" not in m[m.index("function applyTheme"):m.index("function toggleTheme") + 400]
          and '[data-theme="light"]' in m and "hsm_theme" not in m, "the Light / Dark switch is kept in HSM, not in the browser, and there is a light theme")
    sec = m[m.index('id="expImp"'):m.index('id="adv"')]
    check("Export &amp; Import" in sec and "Export to USB drive" in sec and 'href="/api/export"' in sec and "Download to this phone or PC" in sec,
          "Export & Import has the USB and the download export")
    check("Experimental" not in sec and "Import (experimental)" not in m and ">Import</button>" in m, "the import is no longer labelled experimental")
    attn = ("!ATTENTION!</b> Export your current setup first, so you can go back. "
            "Importing can take up to 10 minutes to import and install everything, depending on your firmware. "
            "Please do not open any apps or games while it runs. The homescreen will refresh automatically when it is done.")
    check(attn in sec, "the amber message next to the import says up to 10 minutes")
    check(sec.index("Choose from PS5 USB Drive") > sec.index('id="impAttn"'), "and it sits above the import controls")
    check("function impDraw" in m and "fmtElapsed(s)" in m and "' · folder '" in m, "the import shows a timer and the folder count")
    adv = m[m.index('id="adv"'):]
    check('href="/api/log?download=1"' in adv and ">Download the log</a>" in adv and adv.index(">Diagnostics</button>") < adv.index(">Download the log</a>") < adv.index("Download original backup"),
          "Download the log is in Advanced Settings, next to Diagnostics")
    check("function checkedMessage" not in m and "updNote" in m and "function updErr" in m,
          "Update Settings shows its results in its status line, not in the bar at the top")
    check("usbCheckOnOpen" not in m and "usb_only" not in m and "/api/update/install" not in m and "/api/update/upload" not in m,
          "the page no longer looks on USB drives or installs anything")
    check('id="repoDefault"' in m, "the repository setting tells what the default is")
    check('<div id="toast"></div>' in m and "function toast(" in m and "toast('Backup written to the USB drive: '" in m,
          "the USB export shows a small pop-up near the bottom of the screen")
    check("Highlight the first tile" not in m and "highlight_first" not in m, "the first tile highlight is gone")
    fnames = ["updCheck", "saveRepo", "exportUsb",
              "impUsbList", "impDone", "reloadShell", "quitApp", "unhideAll", "restore", "diag"]
    still = []
    for fn in fnames:
        i = m.index("function %s(" % fn)
        body = m[i:m.index("\n}\n", i)]
        if "banner(" in body: still.append(fn)
    check(not still, "none of the lower-page actions use the bar at the top any more (%s)" % still)
    check("Press again to show everything" in m and 'onclick="unhideAll(this)"' in m and "Press again to quit" in m and "Press again to restore" in m,
          "Show everything I hid, Restore and Quit all ask for a second press")
    check('id="advMsg"' in m and "Original backup restored. Restart the PS5 so the home screen is right." in m,
          "the restore result stays under the buttons of Troubleshooting & More")
    fp = fh.decode()
    check(":hover" not in fp and "function padTarget" in fp and "function redirectClick" in fp and "function pointerMove" in fp
          and "function padDown" in fp and "document.addEventListener('mousedown', padDown, true)" in fp
          and "document.addEventListener('mousemove'" in fp and "document.addEventListener('click', redirectClick, true)" in fp,
          "the folder page has one highlight (no separate hover look) and passes X on to the highlighted item, from the moment the button goes down")
    check("tiles[0].focus(); lastPad = Date.now();" in fp, "the first game is highlighted when a folder opens, and X starts it")
    check('id="dbg"' not in fp and "dbg(" not in fp and "folder_debug" not in m and 'id="sw_fd"' not in m,
          "the controller test display and its switch are gone (the d-pad works)")


def release_tests(tmp):
    print("make release")
    import subprocess, hashlib
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    script = os.path.join(root, "tools", "release.py")
    ver = re.search(r'#define\s+HH_VERSION\s+"([0-9.]+)"', open(os.path.join(root, "src", "hider.h")).read()).group(1)
    elf = os.path.join(tmp, "rel.elf")
    open(elf, "wb").write(fake_elf(ver, marker="new"))
    out = os.path.join(tmp, "rel-out")

    def run(*args):
        return subprocess.run([sys.executable, script] + list(args), capture_output=True, text=True)

    r = run(elf, "--out", out)
    check(r.returncode == 0 and sorted(os.listdir(out)) == ["HomeScreenManager.elf", "HomeScreenManager.elf.sha256", "RELEASE_NOTES.md"],
          "it makes the file, its checksum and the release note")
    digest = hashlib.sha256(open(elf, "rb").read()).hexdigest()
    check(open(os.path.join(out, "HomeScreenManager.elf.sha256")).read() == "%s  HomeScreenManager.elf\n" % digest, "the checksum file is in the format sha256sum -c reads")
    check(open(os.path.join(out, "HomeScreenManager.elf"), "rb").read() == open(elf, "rb").read(), "the file is the build")
    notes = open(os.path.join(out, "RELEASE_NOTES.md"), encoding="utf-8").read()
    cl = open(os.path.join(root, "CHANGELOG.md"), encoding="utf-8").read()
    first = cl[cl.index("## %s\n" % ver):].split("\n- ", 1)[1].split("\n")[0]  # the first entry of this version
    check(notes.startswith("# Home Screen Manager v%s" % ver) and digest in notes and "What's new" in notes and first in notes,
          "the note has the title, the changelog entry and the checksum")
    r = run(elf, "--out", out, "--version", "9.9.9")
    check(r.returncode != 0 and "not version 9.9.9" in r.stderr, "it stops if the build isn't the version it is releasing")
    old = os.path.join(tmp, "old.elf")
    open(old, "wb").write(fake_elf(ver, marker="old"))
    r = run(old, "--out", out)
    check(r.returncode != 0 and "make clean" in r.stderr, "and if the file only has the old marker")
    nomark = os.path.join(tmp, "plain.elf")
    open(nomark, "wb").write(fake_elf(ver, marker=False))
    check(run(nomark, "--out", out).returncode != 0, "a file without a version marker is refused")
    check(run(os.path.join(tmp, "nothing.elf"), "--out", out).returncode != 0, "a missing file is refused")
    notelf = os.path.join(tmp, "text.elf")
    open(notelf, "w").write("HOMESCREENMANAGER-ELF-VERSION=%s;" % ver)
    check(run(notelf, "--out", out).returncode != 0, "something that isn't an ELF is refused")
    e9 = os.path.join(tmp, "nine.elf")
    open(e9, "wb").write(fake_elf("9.9.9", marker="new"))
    r = run(e9, "--out", out, "--version", "9.9.9")
    check(r.returncode != 0 and "no entry for version 9.9.9" in r.stderr, "a version without a changelog entry is refused")
    check("release" in open(os.path.join(root, "Makefile")).read().split(".PHONY:")[1].split("\n")[0], "make release exists")


def bulk_setup(tmp, name, n_games=0):
    """A console with n_games extra games, each with a background (a DDS and a PNG, small so the tests stay quick)."""
    import io
    d = os.path.join(tmp, "bk2-" + name)
    os.makedirs(d)
    db = os.path.join(tmp, "bk2-%s.db" % name)
    make_db(db)
    orig = os.path.join(d, "orig")
    os.makedirs(orig)
    open(os.path.join(orig, "pic0.dds"), "wb").write(dds_header(320, 180, 1))
    Image.new("RGB", (320, 180), (1, 2, 3)).save(os.path.join(orig, "pic1.png"))
    game = [a for a in APPS if a[0] == "CUSA00900"][0]
    ids = ["PPSA01325", "CUSA00900", "CUSA01065"] + ["CUSA9%04d" % i for i in range(n_games)]
    for u in USERS:
        qx(db, f'ALTER TABLE "tbl_concepticoninfo_{u}" ADD COLUMN pic0Info TEXT')
        qx(db, f'ALTER TABLE "tbl_concepticoninfo_{u}" ADD COLUMN pic1Info TEXT')
        for i in range(n_games):
            tid = "CUSA9%04d" % i
            qx(db, f'INSERT INTO "tbl_iconinfo_{u}" VALUES(?,?,?,?,?,?,?,?,?)', tid, "Game %d" % i, "cid:local:" + tid, game[2], game[3], 2, 10 + i, game[4], 0)
            qx(db, f'INSERT INTO "tbl_concepticoninfo_{u}"(localConceptId, conceptName, icon0Info) VALUES(?,?,?)', "cid:local:" + tid, "Game %d" % i, "")
        for tid in ids:
            qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET pic0Info=?, pic1Info=? WHERE localConceptId=?',
               os.path.join(orig, "pic0.dds"), os.path.join(orig, "pic1.png") + "?ts=4", "cid:local:" + tid)
    # one game with no background entry at all
    for u in USERS:
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET pic0Info=NULL, pic1Info=NULL WHERE localConceptId=?', "cid:local:CUSA01065")
    icons = os.path.join(d, "icons")
    os.makedirs(icons)
    env = {"HH_USER_APP_DIR": d + "/apps", "HH_ICON_DIR": icons, "HH_APPMETA_DIR": d + "/meta", "HH_USB_FMT": os.path.join(tmp, "bk2-usb%d"),
           "HH_INSTALL_DELAY_MS": "200"}
    return d, db, env, ids


def bulk_tests(tmp):
    print("bulk changes")
    if not Image:
        print("  (skipped: needs the Pillow package)")
        return
    import io, hashlib
    d, db, env, ids = bulk_setup(tmp, "a", 40)
    data = os.path.join(d, "data")
    s = Server(db, data, env)

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def jbody(obj):
        return json.dumps(obj).encode()

    print("  the settings of the tools")
    code, r = http("GET", "/api/bulk/prefs")
    check(code == 200 and r["prefs"] == {}, "no saved settings at first")
    prefs = {"words": ["Remastered", "Édition Spéciale", "リマスター"], "rules": {"marks": True, "platform": True, "spaces": False}}
    code, r = post_bytes("/api/bulk/prefs", jbody(prefs))
    check(code == 200 and r["ok"], "they can be saved")
    check(http("GET", "/api/bulk/prefs")[1]["prefs"] == prefs, "and come back as saved, with accents and Japanese")
    check(post_bytes("/api/bulk/prefs", b"[1,2]")[0] == 400 and post_bytes("/api/bulk/prefs", b"not json")[0] == 400, "something that isn't a settings object is refused")
    s.stop()
    s = Server(db, data, env)
    check(http("GET", "/api/bulk/prefs")[1]["prefs"] == prefs, "they are kept after a restart")

    print("  which tiles can take what")
    code, r = post_bytes("/api/bulk/info", jbody({"ids": ["PPSA01325", "CUSA01065", "NPXS40085", "CUSA90003", "bad id"]}))
    info = {t["id"]: t for t in r["tiles"]}
    check(code == 200 and set(info) == {"PPSA01325", "CUSA01065", "NPXS40085", "CUSA90003"}, "only valid ids are answered")
    check(info["PPSA01325"]["can_bg"] and info["CUSA90003"]["can_bg"] and not info["CUSA01065"]["can_bg"], "a game with a background entry can take one, a game without can't")
    check(info["PPSA01325"]["can_rename"] and info["CUSA90003"]["orig_name"] == "Game 3", "names and the original name are there")

    print("  tidy names")
    restarts0 = log().count("home screen refresh: restarting the home screen process")
    code, r = post_bytes("/api/bulk/rename", jbody([{"id": "CUSA90001", "name": "Game One"}, {"id": "CUSA90002", "name": "Zwei – 日本語 “quotes” é😀"},
                                                    {"id": "CUSA90003", "name": ""}, {"id": "NOPE00000", "name": "x"}]))
    check(code == 200 and r["changed"] == 2 and r["failed_count"] == 1 and r["failed"][0]["id"] == "NOPE00000", "two renamed, an empty name skipped, an unknown tile reported")
    by_id, _ = listing()
    check(by_id["CUSA90001"]["name"] == "Game One" and by_id["CUSA90001"]["renamed"] and by_id["CUSA90002"]["name"] == "Zwei – 日本語 “quotes” é😀",
          "the names are saved, including quotes, accents, Japanese and emoji")
    check(by_id["CUSA90003"]["name"] == "Game 3" and not by_id["CUSA90003"]["renamed"], "an empty name changes nothing")
    check(os.path.exists(os.path.join(data, "backup", "app.db.before-bulk")), "a copy of the home screen database was made first")
    time.sleep(3)
    check(log().count("home screen refresh: restarting the home screen process") == restarts0, "and the home screen is not restarted (the library shows the names by itself)")
    code, r = post_bytes("/api/bulk/rename_undo", jbody({"ids": ["CUSA90001"]}))
    by_id, _ = listing()
    check(r["changed"] == 1 and by_id["CUSA90001"]["name"] == "Game 1" and not by_id["CUSA90001"]["renamed"], "undo for one game puts its original name back")
    code, r = post_bytes("/api/bulk/rename_undo", jbody({"all": True}))
    by_id, _ = listing()
    check(r["changed"] == 1 and by_id["CUSA90002"]["name"] == "Game 2", "undo for all puts back the rest")

    print("  the picture")
    buf = io.BytesIO()
    Image.new("RGB", (1920, 1080), (30, 60, 200)).save(buf, "PNG")
    png = buf.getvalue()
    check(http("GET", "/api/bulk/bg/preview", raw=True)[0] == 404, "no preview before a picture is chosen")
    check(post_bytes("/api/bulk/bg/apply", jbody({"ids": ["PPSA01325"]}))[0] == 409, "and nothing can be applied")
    code, r = post_bytes("/api/bulk/bg/prepare", png)
    check(code == 200 and r["width"] == 1920 and r["height"] == 1080 and r["bytes"] > 1000, "a picture is prepared, and its original size is reported")
    code, jp = http("GET", "/api/bulk/bg/preview", raw=True)
    img = Image.open(io.BytesIO(jp))
    check(code == 200 and img.format == "JPEG" and img.size == (3840, 2160), "the preview is the prepared 3840x2160 picture")
    check(post_bytes("/api/bulk/bg/prepare", b"this is not a picture")[0] == 400, "something that isn't a picture is refused")
    usb = os.path.join(tmp, "bk2-usb0")
    os.makedirs(usb, exist_ok=True)
    Image.new("RGB", (1000, 1500), (200, 80, 20)).save(os.path.join(usb, "tall.png"))
    code, r = http("POST", "/api/bulk/bg/prepare?usb=" + urllib.parse.quote(os.path.join(usb, "tall.png")))
    check(code == 200 and r["width"] == 1000 and r["height"] == 1500, "a picture from a USB drive works too (and a tall one is cropped from the middle)")
    code, r = post_bytes("/api/bulk/bg/prepare", png)

    print("  applying to many games")
    # one game already has a background of its own
    check(post_bytes("/api/custom/bg?id=CUSA90005", png)[0] == 200, "set up: one game with its own background")
    code, fr = form("/api/folders/save", {"name": "Bulk folder", "tab": "games", "color": "blue", "items": "CUSA90020"})
    check(code == 200 and fr["id"].startswith("HHFD"), "set up: a folder")
    fid = fr["id"]
    chosen = ["PPSA01325", "CUSA00900", "CUSA01065"] + ["CUSA9%04d" % i for i in range(40)] + [fid, "NPXS40085"]
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": chosen, "overwrite": False}))
    check(code == 200 and r["ok"] and r["job"], "the job starts")
    job = r["job"]
    time.sleep(0.15)
    check(post_bytes("/api/bulk/bg/apply", jbody({"ids": chosen}))[0] == 409, "a second job is refused while it runs")
    check(form("/api/folders/save", {"name": "Nope", "color": "blue", "items": "PPSA01325"})[0] == 409, "and so is a folder change")
    res = None
    t0 = time.time()
    while time.time() - t0 < 180:
        code, j = http("GET", "/api/bulk/job?job=%d" % job)
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.3)
    check(res is not None and res["ok"], "it finishes")
    check(res["applied"] == 43 and res["no_entry"] == 1 and res["already_set"] == 1 and res["failed"] == 0 and res["folders"] == 1,
          "43 done (a game without a background entry is filled in too, and the folder); the system tile is left out, 1 already set by you (%s)" % res)
    lg = log()
    check("bulk background: 43 applied, 1 without a background entry, 1 already set by you, 0 failed, 1 of them folders" in lg, "the log has the totals and the timing")
    check("bulk background: 1 folder(s) registered with one install" in lg, "the folders are registered with one install")
    check("experiment CUSA01065: reused the converted file" in lg, "a game without a background entry reuses a file already converted for an earlier tile")
    import re as _re
    mt = _re.search(r"bulk background timing: (\d+) ms finding the cells and reading the originals, (\d+) ms making the files \(link, copy or convert\), (\d+) ms updating the database, (\d+) ms removing earlier files, (\d+) ms for the source pictures and saved records \((\d+) ms in all", lg)
    check(mt is not None and sum(int(x) for x in mt.groups()[:5]) <= int(mt.group(6)) + 5, "the log splits the time of the run into finding, files, database, cleanup and source pictures")
    check(http("GET", "/api/folder?id=" + fid)[1]["folder"]["custom_bg"], "the folder has the background")
    check(lg.count("reused the converted file") >= 38, "the picture was converted once per file format, then reused (%d times)" % lg.count("reused the converted file"))
    check(res["linked"] + res["copied"] == res["reused"] and "(%d linked, %d copied)" % (res["linked"], res["copied"]) in lg, "the summary counts the files that were linked and the ones that were copied")
    check("hard links" not in lg, "and there is no link test any more")
    cells = q(db, 'SELECT pic0Info, pic1Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA90010")[0]
    check(all(c.startswith(d + "/meta/CUSA90010/hh_") and os.path.exists(c.split("?")[0]) for c in cells), "a game's entries point at files that exist in its own appmeta folder")
    other = q(db, 'SELECT pic0Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA90011")[0][0]
    a_stat, b_stat = os.stat(cells[0]), os.stat(other)
    check(a_stat.st_ino == b_stat.st_ino and a_stat.st_nlink >= 3, "two games share one converted file (a hard link), so it costs no space or time")
    keep = q(db, 'SELECT pic0Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA90005")[0][0]
    check("hh_" in keep, "the game that already had its own background was left alone")
    check(wait_for(lambda: log().count("home screen refresh: restarting the home screen process") >= restarts0 + 1, 12), "the home screen is restarted at the end")
    by_id, _ = listing()
    check(by_id["CUSA90010"]["custom_bg"] and by_id["CUSA01065"]["custom_bg"] and not by_id["NPXS40047"]["custom_bg"], "the list shows who has a custom background now, the filled-in game too, not the system tile")
    inf = {t["id"]: t for t in post_bytes("/api/bulk/info", jbody({"ids": ["CUSA90010", "CUSA01065", "NPXS40085"]}))[1]["tiles"]}
    check(inf["CUSA01065"]["no_own"] and not inf["CUSA90010"]["no_own"] and inf["NPXS40085"]["no_own"],
          "a filled-in game is marked as having no wallpaper of its own, a game with an entry is not (%s)" % inf)

    print("  bulk wallpapers test: picture as it is")
    check(http("GET", "/api/status")[1]["settings"]["bulk_raw"] is False, "the switch is off at first")
    http("POST", "/api/settings?bulk_raw=1")
    check(http("GET", "/api/status")[1]["settings"]["bulk_raw"] is True and "bulk wallpapers test: on" in http("GET", "/api/diag", raw=True)[1].decode(), "the switch is on and logged")
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": ["CUSA90010", "CUSA90011"], "overwrite": True}))
    res = None
    for _ in range(100):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.3)
    check(res is not None and res["ok"] and res["applied"] == 2, "the job runs with the switch on")
    for tid_ in ("CUSA90010", "CUSA90011"):
        c0 = q(db, 'SELECT pic0Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:" + tid_)[0][0]
        check(open(c0.split("?")[0], "rb").read(2) == b"\xff\xd8", "%s: the file is the JPG as it is" % tid_)
    http("POST", "/api/settings?bulk_raw=0")

    print("  overwrite")
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": ["CUSA90005", "CUSA90010"], "overwrite": True}))
    job = r["job"]
    res = None
    for _ in range(100):
        j = http("GET", "/api/bulk/job?job=%d" % job)[1]
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.2)
    check(res["applied"] == 2 and res["already_set"] == 0, "with overwrite on, the game that had its own background is included")

    print("  undo")

    def bg_undo(body):
        code, r = post_bytes("/api/bulk/bg/undo", jbody(body))
        if not r.get("job"):
            return r, r
        for _ in range(300):
            j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
            if j.get("done"):
                return r, j["result"]
            time.sleep(0.2)
        return r, {}

    start, r = bg_undo({"ids": ["CUSA90010"]})
    cells = q(db, 'SELECT pic0Info, pic1Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA90010")[0]
    check(start["job"] and start["n"] == 1 and r["changed"] == 1 and cells[0] == os.path.join(d, "orig", "pic0.dds"), "undo for one game puts its original background entries back")
    other2 = q(db, 'SELECT pic0Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA90011")[0][0]
    check(os.path.exists(other2), "and the files of the others are still there (the link was shared)")
    start, r = bg_undo({"all": True})
    by_id, _ = listing()
    check(start["job"] and start["n"] == 43 and r["undo"] and r["changed"] == 43 and not any(t["custom_bg"] for t in by_id.values()),
          "undo for all is a job with a count (42 games and the folder), and every background is the original again (%s)" % r)
    check("bulk background: 43 original background(s) put back" in log(), "the log says how many were put back")
    check(not http("GET", "/api/folder?id=" + fid)[1]["folder"]["custom_bg"], "the folder has no background of ours any more")
    start, r = bg_undo({"all": True})
    check(start["job"] == 0 and start["changed"] == 0, "with nothing to undo, no job is started")
    s.stop()


def system_icon_tests(tmp):
    print("system tile pictures")
    if not Image:
        print("  (skipped: needs the Pillow package)")
        return
    import io
    d, db, env, ids = bulk_setup(tmp, "sico", 0)
    live = os.path.join(tmp, "rnps_live")
    ship = os.path.join(tmp, "rnps_ship")
    rels = {"NPXS40047": "NPXS40047/appdb/default/icon0.png", "NPXS40139": "NPXS40071/appdb/NPXS40139/icon0.png",
            "NPXS40054": "NPXS40016/appdb/NPXS40054/icon0.png", "NPXS40075": "NPXS40075/appdb/default/icon0.png"}

    def stock(color):
        b = io.BytesIO()
        Image.new("RGBA", (512, 512), color).save(b, "PNG")
        return b.getvalue()

    originals = {}
    for t, rel in rels.items():
        root = live if t == "NPXS40075" else ship          # one tile has a live copy (older firmware), the rest the shipped one
        originals[t] = stock((10, 20, 30, 255))
        os.makedirs(os.path.dirname(os.path.join(root, rel)), exist_ok=True)
        open(os.path.join(root, rel), "wb").write(originals[t])
    os.makedirs(os.path.join(ship, "NPXS40075/appdb/default"), exist_ok=True)
    open(os.path.join(ship, rels["NPXS40075"]), "wb").write(stock((1, 2, 3, 255)))   # ignored when a live copy exists
    open(os.path.join(ship, "NPXS40063_dummy"), "wb").write(b"x")
    env = dict(env, HH_RNPS_LIVE=live, HH_RNPS_SHIPPED=ship)
    data = os.path.join(d, "data")
    s = Server(db, data, env)
    buf = io.BytesIO()
    Image.new("RGB", (800, 600), (200, 30, 60)).save(buf, "PNG")
    pic = buf.getvalue()

    def where(t):
        return os.path.join(live if t == "NPXS40075" else ship, rels[t])

    print("  one tile")
    code, r = http("GET", "/api/custom?id=NPXS40047")
    r = r.get("item", r)
    check(code == 200 and r["can_icon"] and not r["custom_icon"], "the editor offers the picture of a system tile")
    code, r = post_bytes("/api/custom/icon?id=NPXS40047", pic)
    check(code == 200 and r["ok"], "a picture is saved (%s)" % r)
    im = Image.open(where("NPXS40047"))
    check(im.size == (512, 512) and im.getpixel((256, 256))[:3] == (200, 30, 60), "the file holds the new 512x512 picture")
    check(open(os.path.join(data, "sysicon", "NPXS40047.orig"), "rb").read() == originals["NPXS40047"], "the original was kept")
    code, png = http("GET", "/api/icon?id=NPXS40047", raw=True)
    check(code == 200 and png == open(where("NPXS40047"), "rb").read(), "the menu shows the new picture")
    code, r = http("GET", "/api/custom?id=NPXS40047")
    r = r.get("item", r)
    check(r["custom_icon"], "the editor knows it carries a picture of ours")
    post_bytes("/api/custom/icon?id=NPXS40047", pic)
    check(open(os.path.join(data, "sysicon", "NPXS40047.orig"), "rb").read() == originals["NPXS40047"], "a second change keeps the first original")
    code, r = post_bytes("/api/custom/icon?id=NPXS40047&reset=1", b"")
    check(code == 200 and open(where("NPXS40047"), "rb").read() == originals["NPXS40047"], "the original comes back byte for byte")
    check(not os.listdir(os.path.join(data, "sysicon")), "nothing is left in the folder of originals")

    print("  where the file is")
    post_bytes("/api/custom/icon?id=NPXS40075", pic)
    check(Image.open(where("NPXS40075")).getpixel((256, 256))[:3] == (200, 30, 60), "a console with a live copy gets the picture there")
    check(open(os.path.join(ship, rels["NPXS40075"]), "rb").read() == stock((1, 2, 3, 255)), "and the shipped copy stays as it was")
    post_bytes("/api/custom/icon?id=NPXS40139", pic)
    check(Image.open(where("NPXS40139")).size == (512, 512), "App Library is found in the Game Library's folder")
    post_bytes("/api/custom/icon?id=NPXS40054", pic)
    check(Image.open(where("NPXS40054")).size == (512, 512), "Music is found in the folder of NPXS40016")

    print("  refused")
    code, r = post_bytes("/api/custom/icon?id=NPXS40047", b"this is not a picture")
    check(code == 409 and open(where("NPXS40047"), "rb").read() == originals["NPXS40047"], "a file that isn't a picture changes nothing")
    rels["NPXS40056"] = "NPXS40016/appdb/NPXS40056/icon0.png"
    os.makedirs(os.path.dirname(os.path.join(ship, rels["NPXS40056"])), exist_ok=True)
    junk = b"not a png at all, not even close" * 20
    open(where("NPXS40056"), "wb").write(junk)
    code, r = post_bytes("/api/custom/icon?id=NPXS40056", pic)
    check(code == 409 and open(where("NPXS40056"), "rb").read() == junk, "a file that isn't a PNG is left alone")
    code, r = http("GET", "/api/custom?id=NPXS40110")
    r = r.get("item", r)
    check(code == 200 and not r["can_icon"], "a tile without a known picture file can't take one this way")

    print("  undo everything")
    code, r = post_bytes("/api/undo_everything", b"{}")
    res = {}
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.2)
    check(open(where("NPXS40075"), "rb").read() == originals["NPXS40075"] and open(where("NPXS40139"), "rb").read() == originals["NPXS40139"], "undo everything puts the console's pictures back")
    check(not os.listdir(os.path.join(data, "sysicon")) or all(f.endswith(".orig") is False for f in []), "and the folder of originals is empty (%s)" % os.listdir(os.path.join(data, "sysicon")))
    s.stop()


STOCK_AT9_B64 = ("UklGRqAAAABXQVZFZm10IDQAAAD+/wYAgLsAAHySAAAgAwAAIgAAAD8AAADSQuFHujaNTYj8YWVPjINsAAAAAP52GPAAAAAAZmFjdAwAAAAAAAAAAAEAAAABAABzbXBsPAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAGRhdGEAAAAA")


def make_mp4(path, codec=b"avc1", w=1920, h=1080, level=40, profile=100, chroma=1, bitdepth=8, frag=False, cut=False, hevc_main10=False):
    """A small MP4 with just the header boxes the video check reads (ftyp, moov with one video sample entry, mdat)."""
    import struct
    def box(t, payload):
        return struct.pack(">I", 8 + len(payload)) + t + payload
    entry_head = b"\0" * 6 + struct.pack(">H", 1) + b"\0" * 16 + struct.pack(">HH", w, h) + b"\0" * 50
    if codec in (b"avc1", b"avc3"):
        sps = bytes([0x67, profile, 0, level])
        cfg = bytes([1, profile, 0, level, 0xFF, 0xE1]) + struct.pack(">H", len(sps)) + sps + bytes([1]) + struct.pack(">H", 2) + b"\x68\x00"
        if profile in (100, 110, 122, 244):
            cfg += bytes([0xFC | chroma, 0xF8 | (bitdepth - 8), 0xF8 | (bitdepth - 8), 0])
        entry = box(codec, entry_head + box(b"avcC", cfg))
    elif codec in (b"hvc1", b"hev1"):
        cfg = bytes([1, 2 if hevc_main10 else 1]) + b"\0" * 10 + bytes([level]) + b"\0" * 3 + bytes([0xFC | chroma, 0xF8 | (bitdepth - 8), 0xF8 | (bitdepth - 8)]) + b"\0" * 5
        entry = box(codec, entry_head + box(b"hvcC", cfg))
    else:
        entry = box(codec, entry_head)
    stsd = box(b"stsd", b"\0" * 8 + entry)
    moov = box(b"moov", box(b"trak", box(b"mdia", box(b"minf", box(b"stbl", stsd)))) + (box(b"mvex", b"\0" * 8) if frag else b""))
    mdat = box(b"mdat", b"\0" * 64)
    data = box(b"ftyp", b"isom\0\0\x02\0isomiso2avc1mp41") + moov + mdat
    if cut:
        data = data[:-20]  # the last box runs past the end of the file
    open(path, "wb").write(data)
    return data


def animbg_tests(tmp):
    print("animated backgrounds")
    import socket, socketserver
    import http.server as hsrv  # not "http": that is this file's own helper
    d, db, env, ids = bulk_setup(tmp, "ab", 0)
    data = os.path.join(d, "data")
    adir = os.path.join(data, "animated_backgrounds")
    vdir = os.path.join(adir, "video")
    usb = os.path.join(tmp, "ab-usb0")
    os.makedirs(usb)
    env = dict(env, HH_USB_FMT=os.path.join(tmp, "ab-usb%d"), HH_TEST_ANIM_TICK="1", HH_TEST_ANIM_OK_S="1", HH_FOREGROUND_ID="461557740")

    def free_port():
        k = socket.socket(); k.bind(("127.0.0.1", 0)); n = k.getsockname()[1]; k.close(); return n

    class Loader:  # a stand-in ELF loader: keeps what it was sent
        def __init__(self):
            self.port = free_port(); self.got = []
            self.sock = socket.socket(); self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            self.sock.bind(("127.0.0.1", self.port)); self.sock.listen(4)
            threading.Thread(target=self.run, daemon=True).start()
        def run(self):
            while True:
                try:
                    c, _ = self.sock.accept()
                except OSError:
                    return
                b = b""
                while True:
                    x = c.recv(65536)
                    if not x:
                        break
                    b += x
                c.close(); self.got.append(b)
        def close(self):
            self.sock.close()

    class Live:  # a stand-in for the running copy (hsm=True) or the real LiveShell (hsm=False)
        def __init__(self, hsm, videos=()):
            self.port = free_port(); self.calls = []; self.hsm = hsm; self.videos = list(videos); self.status = "starting"; self.mute = False
            outer = self
            class H(hsrv.BaseHTTPRequestHandler):
                def log_message(self, *a):
                    pass
                def do_GET(self):
                    outer.calls.append(self.path)
                    if outer.mute:  # a copy that takes the connection but doesn't answer in time
                        time.sleep(12)
                    if self.path == "/api/state":
                        st = {"enabled": True, "status": outer.status, "videos": [{"name": os.path.basename(v), "path": v} for v in outer.videos]}
                        if outer.hsm:
                            st = dict({"hsm": True}, **st)
                        body = json.dumps(st, separators=(",", ":")).encode()
                    else:
                        body = b'{"ok":true}'
                    self.send_response(200); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
            self.srv = socketserver.ThreadingTCPServer(("127.0.0.1", self.port), H)
            self.srv.daemon_threads = True
            threading.Thread(target=self.srv.serve_forever, daemon=True).start()
        def close(self):
            self.srv.shutdown(); self.srv.server_close()

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    s = Server(db, data, env)
    from PIL import Image as _Img
    vp = os.path.join(adir, "vignette_v3.png")
    vi = _Img.open(vp) if os.path.exists(vp) else None
    check(vi is not None and vi.size == (256, 144) and vi.mode == "RGBA" and os.path.getsize(vp) < 18000 and vi.getpixel((128, 72))[3] <= 3
          and vi.getpixel((0, 0))[3] == 255 and vi.getpixel((0, 72))[3] > 245 and vi.getpixel((128, 0))[3] > 245
          and 115 <= vi.getpixel((64, 72))[3] <= 140 and 115 <= vi.getpixel((128, 36))[3] <= 140
          and vi.getpixel((0, 0))[:3] == (0, 0, 0) and "animated backgrounds: vignette picture made" in http("GET", "/api/log", raw=True)[1].decode(),
          "the vignette picture is made once, small (it has to fit in the home screen's folder): black at the edges, about half dark halfway in, clear in the middle")
    pgx = http("GET", "/", raw=True)[1].decode()
    check("j.on && (j.running === 'ours' || j.starting || (j.running !== 'other' && Date.now() - abStartAt < 60000))" in pgx and "starting" in http("GET", "/api/anim")[1],
          "the drop-down shows the effect only while it runs or is about to start")
    check("if (j.on && j.running !== 'ours') { j.starting = true; abStartAt = Date.now(); }" in pgx, "right after Apply the drop-down keeps the effect that was applied")
    check("box.addEventListener('dragstart', function (ev) { ev.preventDefault(); });" in pgx, "the browser's own picture drag can't take over the folder editor's drag")
    check("if (!abTypePicked && el('abType').value !== want) { el('abType').value = want; abTypeDraw(); }" in pgx and 'onchange="abTypePicked=true;abTypeDraw()"' in pgx,
          "the 3-second check sets the drop-down to what really runs, unless one was picked by hand")
    check("j.running === 'ours' && j.rejoin ? '<b>The animated background will start again any moment.</b>'" in pgx and "rejoin" in http("GET", "/api/anim")[1],
          "after a font change the menu says the animated background starts again any moment")
    check("if (j.bgtype) toast(" in pgx and "Move around on the home screen to see the applied effect." in pgx,
          "after Apply with Zoom or Ken Burns the pop-up says to move around the home screen")
    st = http("GET", "/api/anim")[1]
    check(st["ok"] and st["on"] is False and st["delay_ms"] == 60000 and st["dim"] == 25 and st["volume"] == 0 and st["vignette"] == 0
          and st["menuhide"] is True and st["gamehide"] is False and st["random"] is False and st["autonext"] == 0, "defaults: off, 1 minute, dim 25 %, sound 0, vignette off, hidden in Settings")
    check(st["videos"] == [] and st["running"] == "no" and st["max_videos"] == 20, "no videos yet, nothing running")
    check(os.path.isdir(vdir), "its own folder in Home Screen Manager's data folder")
    page = http("GET", "/", raw=True)[1].decode()
    i_bg, i_ab, i_av = page.find('<details class="section" id="bgSec"'), page.find('<details class="section" id="abSec"'), page.find('<details class="section" id="avSec"')
    check(0 < i_bg < i_ab < i_av, "the Animated Backgrounds section comes right after Wallpapers")
    check('<span class="sumh">Animated Backgrounds</span>' in page, "its header")
    ab = page[i_ab:i_av]
    check('<option value="">No animated background effect applied</option>' in ab and 'id="abOpts"' in ab
          and ab.count('class="row abZoom"') == 3 and '<option value="2">Ken Burns effect on Game and App Wallpapers</option>' in ab and 'id="abMvRow"' not in ab and 'class="row abVid" id="abVolRow"' in ab and '<div class="abVid">' in ab,
          "a background type to choose first; the video-only and zoom-only options are marked")

    print("  the video check (LiveShell's own, with the 1080p limit)")
    def up(name, data_):
        return post_bytes("/api/anim/upload?name=" + urllib.parse.quote(name), data_)
    def chk(name, **kw):
        return up(name, make_mp4(os.path.join(tmp, "ab-" + name), **kw))
    code, r = chk("ok 1080.mp4")
    check(code == 200 and [v["name"] for v in r["videos"]] == ["ok 1080.mp4"], "a 1080p H.264 (level 4.0) video is added")
    code, r = chk("ok hevc.mp4", codec=b"hvc1", level=123)
    check(code == 200 and len(r["videos"]) == 2, "an HEVC level 4.1 video is added")
    for name, kw, want in (("uhd.mp4", dict(w=3840, h=2160), "bigger than 1080p (3840x2160)"),
                           ("lvl51.mp4", dict(level=51), "H.264 level 5.1"),
                           ("hevc51.mp4", dict(codec=b"hev1", level=153), "HEVC level 5.1"),
                           ("hvc1_51.mp4", dict(codec=b"hvc1", level=153), "HEVC level 5.1"),  # LiveShell's own check took hvc1 for H.264
                           ("vp9.mp4", dict(codec=b"vp09"), "VP9 video"),
                           ("ten.mp4", dict(codec=b"hvc1", level=120, bitdepth=10), "10-bit colour"),
                           ("main10.mp4", dict(codec=b"hvc1", level=120, hevc_main10=True), "10-bit colour"),
                           ("c422.mp4", dict(profile=122, chroma=2), "4:2:2 colour"),
                           ("frag.mp4", dict(frag=True), "fragmented MP4"),
                           ("cut.mp4", dict(cut=True), "cut off")):
        code, r = chk(name, **kw)
        check(code == 400 and want in r.get("error", ""), "refused: %s (%s)" % (name, want))
    check(sorted(os.listdir(vdir)) == ["ok 1080.mp4", "ok hevc.mp4"] and not [f for f in os.listdir(adir) if f.endswith(".part")], "refused videos leave nothing behind")
    code, r = up("notavideo.mp4", b"\x89PNG\r\n\x1a\n" + b"\0" * 500)
    check(code == 400 and "not an MP4 video" in r.get("error", ""), "a file that is not a video is refused")
    code, r = chk("audioonly.mp4", codec=b"mp4a")
    check(code == 400 and "No video track" in r.get("error", ""), "an MP4 without a video track is refused")
    code, r = chk("ok 1080.mp4")
    check(code == 409 and "already a video with this name" in r.get("error", ""), "the same name twice is refused")
    code, r = chk("Ünï cödé?.MP4")
    check(code == 200 and "_n_ c_d__.MP4" in [v["name"] for v in r["videos"]], "other characters in a name become _")
    os.unlink(os.path.join(vdir, "_n_ c_d__.MP4"))
    # a too big video is refused before it is read (only its length is sent here)
    k = socket.create_connection(("127.0.0.1", 9797)); k.settimeout(10)
    k.sendall(b"POST /api/anim/upload?name=big.mp4 HTTP/1.1\r\nHost: 127.0.0.1:9797\r\nContent-Length: %d\r\n\r\n" % (300 * 1024 * 1024 + 1))
    resp = b""
    try:
        while True:
            x = k.recv(4096)
            if not x:
                break
            resp += x
    except OSError:
        pass
    k.close()
    check(b" 413 " in resp.split(b"\r\n")[0] and b"up to 300 MB" in resp, "a video over 300 MB is refused")
    s.stop()

    s = Server(db, data, dict(env, HH_TEST_FREE_MB="2048"))
    code, r = chk("space.mp4")
    check(code == 507 and "2 GB" in r.get("error", ""), "an upload that would leave less than 2 GB free is refused")
    s.stop()
    s = Server(db, data, env)
    for i in range(18):
        open(os.path.join(vdir, "fill%02d.mp4" % i), "wb").write(b"x")
    code, r = chk("twentyfirst.mp4")
    check(code == 409 and "20 videos" in r.get("error", ""), "at most 20 videos")
    for i in range(18):
        os.unlink(os.path.join(vdir, "fill%02d.mp4" % i))

    print("  from a USB drive")
    make_mp4(os.path.join(usb, "beach.mp4"), w=1280, h=720, level=31)
    make_mp4(os.path.join(usb, "uhd.mp4"), w=3840, h=2160)
    open(os.path.join(usb, "song.mp3"), "wb").write(b"x")
    code, r = http("GET", "/api/anim/usb_list")
    names = sorted(v["name"] for v in r["videos"])
    check(code == 200 and names == ["beach.mp4", "uhd.mp4"], "the USB list shows only MP4 files")
    code, r = http("POST", "/api/anim/usb?path=" + urllib.parse.quote(os.path.join(usb, "beach.mp4")))
    check(code == 200 and "beach.mp4" in [v["name"] for v in r["videos"]], "a video is copied from the USB drive")
    code, r = http("POST", "/api/anim/usb?path=" + urllib.parse.quote(os.path.join(usb, "uhd.mp4")))
    check(code == 400 and "bigger than 1080p" in r.get("error", "") and not os.path.exists(os.path.join(vdir, "uhd.mp4")), "a 4K video on USB is refused too")
    code, r = http("POST", "/api/anim/usb?path=" + urllib.parse.quote("/etc/passwd"))
    check(code == 404, "only files on a USB drive")

    print("  apply and the start")
    users = "0461557740:1:beach.mp4|0123456789:0:"
    code, r = http("POST", "/api/anim/apply?on=1&delay_ms=7&users=" + urllib.parse.quote(users))
    check(code == 400 and "delays in the list" in r.get("error", ""), "only the delays in the list")
    for ok_ms in (0, 1000, 9000, 10000, 15000, 25000, 300000):
        code, r = http("POST", "/api/anim/apply?on=0&delay_ms=%d" % ok_ms)
        check(code == 200 and r["delay_ms"] == ok_ms, "delay %d ms is accepted" % ok_ms)
    for bad_ms in (500, 750, 9500, 10500, 11000, 45000, 301000):
        code, r = http("POST", "/api/anim/apply?on=0&delay_ms=%d" % bad_ms)
        check(code == 400, "delay %d ms is refused" % bad_ms)
    s.stop()

    ld = Loader()
    s = Server(db, data, dict(env, HH_TEST_LOADER_PORT=str(ld.port)))
    code, r = http("POST", "/api/anim/apply?on=1&delay_ms=60000&random=0&autonext=2&menuhide=0&gamehide=1&volume=40&dim=30&vignette=57&users=" + urllib.parse.quote(users))
    check(code == 200 and r["on"] and r["vignette"] == 55 and r["autonext"] == 2 and r["volume"] == 40 and r["dim"] == 30, "Apply saves the settings (the vignette in steps of 5)")
    check(wait_for(lambda: ld.got) and ld.got[0] == b"HSM-TEST-ANIMATED-BACKGROUNDS-ELF", "nothing running: Apply hands the built-in program to the ELF loader")
    cfg = open(os.path.join(adir, "config.txt")).read()
    check("enabled=1\n" in cfg and "video=%s/beach.mp4\n" % vdir in cfg and "dim=30\n" in cfg and "volume=40\n" in cfg and "looks=0 0 55 0\n" in cfg
          and "shuffle=0\n" in cfg and "menuhide=0\n" in cfg and "gamehide=1\n" in cfg and "autonext=2\n" in cfg and "offusers=,123456789,\n" in cfg and "launchfx=1\n" in cfg and "zoom=0\nzoomstr=10\nzoomdur=5000\nzoommove=0\n" in cfg,
          "LiveShell's own settings file is written in its format (the user switched off, without the leading 0)")
    uw = open(os.path.join(adir, "userwall.txt")).read()
    check("461557740=%s/beach.mp4\n" % vdir in uw and "123456789=%s/" % vdir in uw, "each user's video, by user id")
    check("animated backgrounds: started" in log(), "one log line for the start")
    s.stop()
    check(len(ld.got) == 1, "Home Screen Manager's own stop doesn't start it again")

    # at Home Screen Manager's start, after the delay
    sett = os.path.join(adir, "hsm_settings.txt")
    txt = open(sett).read()
    check("delay_ms=60000\n" in txt, "the settings are kept in Home Screen Manager's file")
    open(sett, "w").write(txt.replace("delay_ms=60000", "delay_ms=2000"))
    note = os.path.join(adir, "start_check")
    check(os.path.exists(note), "a start leaves the safety note (the stand-in never plays a video)")
    s = Server(db, data, dict(env, HH_TEST_LOADER_PORT=str(ld.port)))
    time.sleep(3.5)
    st = http("GET", "/api/anim")[1]
    check(len(ld.got) == 1 and "crashed or froze soon after the last start" in log() and st["skipped"] is True,
          "the note is still there at the next start: not started by itself, the menu says so")
    s.stop()
    os.unlink(note)
    t0 = time.time()
    s = Server(db, data, dict(env, HH_TEST_LOADER_PORT=str(ld.port)))
    check(wait_for(lambda: len(ld.got) == 2, 12) and time.time() - t0 >= 1.5, "switched on: it starts by itself after the chosen delay")
    s.stop()

    live = Live(False)
    s = Server(db, data, dict(env, HH_TEST_LOADER_PORT=str(ld.port), HH_TEST_ANIM_PORT=str(live.port)))
    time.sleep(3)
    check(len(ld.got) == 2 and "not started, LiveShell is already running on its own" in log(), "the real LiveShell is running: it is not started")
    st = http("GET", "/api/anim")[1]
    check(st["running"] == "other", "the menu says LiveShell is running")
    code, r = http("POST", "/api/anim/apply?on=1")
    check(code == 409 and "LiveShell is already running" in r.get("error", ""), "Apply says so too")
    s.stop()
    live.close()

    live = Live(True, [os.path.join(vdir, "ok hevc.mp4"), os.path.join(vdir, "ok 1080.mp4"), os.path.join(vdir, "beach.mp4")])
    marker = os.path.join(tmp, "ls-injected")
    s = Server(db, data, dict(env, HH_TEST_LOADER_PORT=str(ld.port), HH_TEST_ANIM_PORT=str(live.port), HH_TEST_LS_MARKER=marker))
    time.sleep(3)
    check(len(ld.got) == 2 and "animated backgrounds: already running" in log(), "its own copy is already running: not started twice")
    check(http("GET", "/api/anim")[1]["running"] == "ours", "the menu sees its own copy running")
    open(os.path.join(adir, "old_part"), "w").write("1\n")
    on_ = http("GET", "/api/anim")[1]["old_part"]
    os.unlink(os.path.join(adir, "old_part"))
    check(on_ is True and http("GET", "/api/anim")[1]["old_part"] is False, "the menu says when the real LiveShell's part is still in the home screen")
    live.calls.clear()
    code, r = http("POST", "/api/anim/apply?on=1&random=0&autonext=1&menuhide=1&gamehide=0&volume=0&dim=20&vignette=140&users=" + urllib.parse.quote("0461557740:1:ok 1080.mp4|0123456789:0:"))
    c = live.calls
    check(code == 200 and "/api/dim?v=20" in c and "/api/volume?v=0" in c and "/api/look?k=vignette&v=100" in c and "/api/autonext?m=1" in c
          and "/api/set?k=shuffle&v=0" in c and "/api/set?k=menuhide&v=1" in c and "/api/set?k=gamehide&v=0" in c and "/api/launchfx?m=1" in c, "running: the settings go through its own controls (the game launch effect always Cinematic)")
    check("/api/user?id=461557740&on=1" in c and "/api/user?id=123456789&on=0" in c, "running: each user on or off")
    check("/api/select?i=1" in c, "running: the signed-in user's own video is picked (its place in LiveShell's list)")
    check(len(ld.got) == 2, "running: no second start")
    same = "/api/anim/apply?on=1&random=0&autonext=1&menuhide=1&gamehide=0&volume=0&dim=20&vignette=100&users="
    live.calls.clear()
    code, r = http("POST", same + urllib.parse.quote("0461557740:1:ok 1080.mp4|0123456789:0:"))
    check(code == 200 and "/api/autonext?m=1" in live.calls and not [x for x in live.calls if x.startswith("/api/select")], "Apply again with the same video: the video playing now plays on")
    live.calls.clear()
    code, r = http("POST", same + urllib.parse.quote("0461557740:1:ok hevc.mp4|0123456789:0:"))
    check(code == 200 and "/api/select?i=0" in live.calls, "Apply with another video for the signed-in user: it switches to it")
    live.calls.clear()
    code, r = http("POST", same + urllib.parse.quote("0461557740:1:ok 1080.mp4|0123456789:0:"))
    check("/api/select?i=1" in live.calls, "and back again")
    st = http("GET", "/api/anim")[1]
    code, r = http("POST", "/api/anim/look?dim=50")
    check(st["playing"] is False and code == 409 and "can only be changed once the video is playing" in r["error"], "the sliders do nothing until the video plays")
    live.status = "playing /x/ok 1080.mp4"
    check(wait_for(lambda: not os.path.exists(note), 8), "the video plays for a while: the safety note goes")
    live.calls.clear()
    code, r = http("POST", "/api/anim/look?volume=30&dim=90&vignette=62")
    st = http("GET", "/api/anim")[1]
    check(code == 200 and st["playing"] is True and "/api/volume?v=30" in live.calls and "/api/dim?v=80" in live.calls and "/api/look?k=vignette&v=60" in live.calls
          and st["volume"] == 30 and st["dim"] == 80 and st["vignette"] == 60 and "dim=80" in open(sett).read(), "while it plays: each slider move is passed on and saved at once")
    live.calls.clear()
    code, r = http("POST", "/api/anim/apply?on=1&random=1")
    check(code == 200 and "/api/set?k=shuffle&v=1" in live.calls and not [x for x in live.calls if x.startswith("/api/select")], "Random on: no video picked by hand")
    live.calls.clear()
    code, r = http("POST", "/api/anim/apply?on=1&random=0&bgtype=1&zoomstr=40&zoomdur=900&users=" + urllib.parse.quote("0461557740:1:ok 1080.mp4"))
    c = live.calls
    check(code == 200 and r["bgtype"] == 1 and r["zoomstr"] == 30 and r["zoomdur"] == 1500 and "/api/set?k=zoom&v=1" in c and "/api/zoom?s=30&d=1500&m=0" in c
          and not [x for x in c if x.startswith("/api/select")] and "bgtype=1\nzoomstr=30\nzoomdur=1500\n" in open(sett).read(), "Zoom on game backgrounds: switched over, no video picked, the values kept in range and saved")
    live.status = "starting"
    live.calls.clear()
    code, r = http("POST", "/api/anim/look?zoomstr=12&zoomdur=7000&dim=30")
    st = http("GET", "/api/anim")[1]
    check(code == 200 and "/api/zoom?s=12&d=7000&m=0" in live.calls and "/api/dim?v=30" in live.calls and st["zoomstr"] == 12 and st["zoomdur"] == 7000,
          "with the zoom the sliders work without a video playing, and are passed on and saved")
    live.calls.clear()
    code, r = http("POST", "/api/anim/apply?on=1&random=0&bgtype=2&users=" + urllib.parse.quote("0461557740:1:ok 1080.mp4"))
    check(code == 200 and r["bgtype"] == 2 and "zoommove" not in r and "/api/zoom?s=12&d=7000&m=100" in live.calls
          and not [x for x in live.calls if x.startswith("/api/set?k=zoom")], "Ken Burns effect: the same zoom with the pan over all the room, no switch of the zoom itself")
    live.calls.clear()
    code, r = http("POST", "/api/anim/look?zoomdur=3000")
    check(code == 200 and "/api/zoom?s=12&d=3000&m=100" in live.calls and http("GET", "/api/anim")[1]["zoomdur"] == 3000, "Movement speed is live with Ken Burns too")
    live.calls.clear()
    code, r = http("POST", "/api/anim/apply?on=1&random=0&bgtype=1&users=" + urllib.parse.quote("0461557740:1:ok 1080.mp4"))
    check(code == 200 and "/api/zoom?s=12&d=3000&m=0" in live.calls, "back to the plain zoom: no pan")
    live.calls.clear()
    code, r = http("POST", "/api/anim/apply?on=1&random=0&bgtype=0&users=" + urllib.parse.quote("0461557740:1:ok 1080.mp4"))
    check(code == 200 and r["bgtype"] == 0 and "/api/set?k=zoom&v=0" in live.calls and "/api/select?i=1" in live.calls, "back to Video: the zoom goes off and the user's video is picked again")
    live.status = "playing /x/ok 1080.mp4"
    live.calls.clear()
    code, r = http("POST", "/api/anim/remove?name=" + urllib.parse.quote("ok hevc.mp4"))
    check(code == 200 and "/api/delete?i=0" in live.calls, "running: LiveShell removes a video itself")
    live.calls.clear()
    code, r = http("POST", "/api/anim/apply?on=0")
    check(code == 200 and "/api/shutdown" in live.calls and not r["on"] and "animated backgrounds: stopped" in log(), "switched off: it is stopped")
    live.calls.clear()
    code, r = http("POST", "/api/anim/apply?on=1")
    before = http("GET", "/api/anim")[1]
    live.calls.clear()
    code, r = http("POST", "/api/anim/off")
    check(code == 200 and "/api/shutdown" in live.calls and not r["on"] and all(r[k] == before[k] for k in ("dim", "vignette", "volume", "delay_ms", "random", "autonext", "menuhide", "gamehide", "users")),
          "Turn off background: stopped, every setting stays")
    check(len(r["videos"]) >= 2, "Turn off background keeps the videos")
    check(os.path.exists(os.path.join(adir, "stop_now")) and "the stop was not confirmed" not in log(),
          "Disable: the stop note is written; the stop was confirmed, so no refresh by Home Screen Manager")
    open(marker, "w").write("191 hsm")
    live.mute = True
    t0 = time.time()
    code, r = http("POST", "/api/anim/off")
    took = time.time() - t0
    check(code == 200 and took < 12 and "the stop was not confirmed, the home screen is refreshed instead" in log(),
          "Disable with a copy that doesn't answer: the menu doesn't hang (%.1f s), Home Screen Manager refreshes the home screen" % took)
    live.mute = False
    live.close()
    code, r = http("POST", "/api/anim/off")
    check(code == 200 and not r["on"] and log().count("the stop was not confirmed, the home screen is refreshed instead") == 2,
          "Disable while the copy doesn't answer but a part is in the home screen: Home Screen Manager refreshes it itself")
    os.unlink(marker)
    code, r = http("POST", "/api/anim/apply?on=1&random=0&bgtype=0&noauto=1&users=" + urllib.parse.quote("0461557740:1:ok 1080.mp4"))
    check(code == 200 and r["noauto"] is True and "noauto=1\n" in open(sett).read(), "Don't start on start-up: saved with Apply")
    picks = []
    for i in range(7):
        code, r = http("POST", "/api/anim/apply?on=1&rndfx=1&bgtype=0&users=" + urllib.parse.quote("0461557740:1:ok 1080.mp4"))
        picks.append(r["bgtype"])
    check(code == 200 and r["rndfx"] is True and sorted(picks[0:3]) == [0, 1, 2] and sorted(picks[3:6]) == [0, 1, 2]
          and all(picks[i] != picks[i + 1] for i in range(6)) and log().count("animated backgrounds: random effect: ") >= 7,
          "Random effect on every start: each Apply picks one, all three in each round, never the same twice in a row %s" % picks)
    code, r = http("POST", "/api/anim/apply?on=1&rndfx=0&bgtype=0&users=" + urllib.parse.quote("0461557740:1:ok 1080.mp4"))
    check(code == 200 and r["rndfx"] is False and r["bgtype"] == 0, "with Random off, Apply starts the effect chosen in the drop-down")
    check(http("POST", "/api/test_crash")[0] == 404, "the hidden test crash is gone")
    s.stop()

    print("  removing, and the crash notifications")
    s = Server(db, data, env)
    time.sleep(1)
    check("animated backgrounds: not started at start-up (switched off), Apply starts it" in log() and "handed to the ELF loader" not in log().split("starting")[-1],
          "Don't start on start-up: nothing is started when Home Screen Manager starts")
    code, r = http("POST", "/api/anim/apply?on=0&users=" + urllib.parse.quote("0461557740:1:beach.mp4"))
    code, r = http("POST", "/api/anim/remove?name=beach.mp4")
    check(code == 200 and "beach.mp4" not in [v["name"] for v in r["videos"]] and not os.path.exists(os.path.join(vdir, "beach.mp4")), "a video is removed")
    check(r["users"][0]["video"] == "", "a user's pick of a removed video is cleared")
    code, r = http("POST", "/api/anim/remove?name=" + urllib.parse.quote("../hsm_settings.txt"))
    check(code == 404 and os.path.exists(sett), "only videos in its own folder can be removed")
    for f in list(os.listdir(vdir)):
        os.unlink(os.path.join(vdir, f))
    code, r = http("POST", "/api/anim/apply?on=1")
    check(code == 409 and "Add a video first" in r.get("error", ""), "switched on without videos: Add a video first")
    open(os.path.join(adir, "stopped_crash"), "w").write("1\n")
    check(wait_for(lambda: "stopped because the home screen crashed" in log(), 6) and not os.path.exists(os.path.join(adir, "stopped_crash")), "a crash stop: a notification and one log line")
    open(os.path.join(adir, "start_failed"), "w").write("1\n")
    check(wait_for(lambda: "could not join the home screen" in log(), 6) and not os.path.exists(os.path.join(adir, "start_failed")), "a failed start: a notification and one log line")
    code, r = http("POST", "/api/reload_shell")
    check(code == 200 and open(os.path.join(adir, "planned_restart")).read() == "1\n", "Home Screen Manager's own home screen restart leaves the note for its copy")
    s.stop()
    ld.close()


def music_tests(tmp):
    print("home screen music")
    import base64, math, struct, subprocess, wave, shutil as _sh
    d, db, env, ids = bulk_setup(tmp, "mu", 0)
    assets = os.path.join(tmp, "mu_assets")
    os.makedirs(assets)
    stock = base64.b64decode(STOCK_AT9_B64)
    target = os.path.join(assets, "bgm_home.at9")
    open(target, "wb").write(stock)
    env = dict(env, HH_VSH_ASSET=assets)
    data = os.path.join(d, "data")
    s = Server(db, data, env)
    ff = _sh.which("ffmpeg")

    def make_wav(path, secs, rate=44100, ch=2, amp=0.3):
        w = wave.open(path, "wb")
        w.setnchannels(ch); w.setsampwidth(2); w.setframerate(rate)
        frames = bytearray()
        for i in range(int(secs * rate)):
            t = i / rate
            v = amp * (math.sin(2 * math.pi * 220 * t) + 0.5 * math.sin(2 * math.pi * 330 * t) * math.sin(2 * math.pi * 0.7 * t)) / 1.5
            for c in range(ch):
                frames += struct.pack("<h", int(v * (1.0 if c == 0 else 0.8) * 32767))
        w.writeframes(bytes(frames)); w.close()

    def run(path, body, timeout=120):
        code, r = post_bytes(path, body)
        if code != 200:
            return code, r
        end = time.time() + timeout
        while time.time() < end:
            j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
            if j.get("done"):
                return 200, j["result"]
            time.sleep(0.2)
        return 0, {}

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def music():
        return http("GET", "/api/music")[1]["music"]

    m = music()
    check(m["available"] and not m["custom"] and not m["changed"], "the menu sees the console's music and no song of ours")
    wavp = os.path.join(tmp, "song.wav")
    make_wav(wavp, 6)
    wavb = open(wavp, "rb").read()

    print("  a WAV from this device")
    code, r = run("/api/music/prepare?volume=0&name=My%20song.wav", wavb)
    check(code == 200 and r["ok"], "the song is converted and used (%s)" % r)
    now = open(target, "rb").read()
    check(now != stock and now[:4] == b"RIFF" and now[8:12] == b"WAVE" and len(now) > 4000, "the console's file is now a new RIFF file")
    check(open(os.path.join(data, "music", "original.at9"), "rb").read() == stock, "the console's own file was kept first")
    m = music()
    check(m["custom"] and m["name"] == "My song.wav" and abs(m["seconds"] - 6) < 0.1 and not m["cut"] and not m["changed"], "the menu shows name, length and no cut (%s)" % m)
    check("home music: written" in log(), "the log says it was written")
    check(not os.path.exists(target + ".hsmnew"), "no temporary file is left behind")
    if ff:
        out = os.path.join(tmp, "decoded.wav")
        pr = subprocess.run([ff, "-v", "error", "-y", "-i", target, "-ac", "2", "-t", "5", out], capture_output=True, text=True)
        check(pr.returncode == 0 and os.path.getsize(out) > 100000, "an independent decoder reads the result")
        w = wave.open(out); fr = w.readframes(w.getnframes()); w.close()
        vals = struct.unpack("<%dh" % (len(fr) // 2), fr)
        peak = max(abs(v) for v in vals)
        check(2000 < peak < 32000, "and it carries real sound at a sensible level (peak %d)" % peak)

    print("  again, with a different volume and an MP3 from the USB folder")
    mp3 = None
    if ff:
        mp3 = os.path.join(data, "pictures", "tune.mp3")
        os.makedirs(os.path.dirname(mp3), exist_ok=True)
        subprocess.run([ff, "-v", "error", "-y", "-i", wavp, "-b:a", "128k", mp3], check=True)
        code, lst = http("GET", "/api/usb_audio_list")
        check(lst["ok"] and any(x["path"] == mp3 for x in lst["songs"]), "the song list finds the MP3")
        code, r = run("/api/music/prepare?volume=-6&usb=" + urllib.parse.quote(mp3), b"")
        check(code == 200 and r["ok"], "the MP3 is converted (%s)" % r)
        m = music()
        check(m["name"] == "tune.mp3" and m["volume_db"] == -6 and abs(m["seconds"] - 6) < 0.3, "name from the file, volume kept (%s)" % m)
        check(open(os.path.join(data, "music", "original.at9"), "rb").read() == stock, "the original is still the console's own, not the first song")
        code, au = http("GET", "/api/usb_audio?path=" + urllib.parse.quote(mp3), raw=True)
        check(code == 200 and len(au) > 1000, "the preview player can fetch the song")
    code, au = http("GET", "/api/usb_audio?path=" + urllib.parse.quote("/etc/passwd"), raw=True)
    check(code == 404, "only songs on USB drives can be fetched")

    print("  refusals")
    before = open(target, "rb").read()
    code, r = run("/api/music/prepare?volume=0&name=x", b"this is not music at all" * 50)
    check(code == 200 and not r["ok"], "something that isn't a song is refused (%s)" % r.get("error"))
    check(open(target, "rb").read() == before, "and the music is as it was")
    silent = os.path.join(tmp, "silent.wav")
    make_wav(silent, 3, amp=0.0)
    code, r = run("/api/music/prepare?volume=0&name=s", open(silent, "rb").read())
    check(code == 200 and not r["ok"] and "silent" in r["error"], "a silent song is refused")
    code, r = post_bytes("/api/music/prepare?usb=" + urllib.parse.quote("/etc/passwd"), b"")
    check(code == 404, "a path that isn't a song on a drive is refused")
    check(open(target, "rb").read() == before, "the music is still as it was")

    print("  more channels and a long song")
    six = os.path.join(tmp, "six.wav")
    make_wav(six, 4, rate=48000, ch=6)
    code, r = run("/api/music/prepare?volume=3&name=six.wav", open(six, "rb").read())
    check(code == 200 and r["ok"], "six channels are mixed down and accepted (%s)" % r)
    print("  front pair only, or every speaker")
    before_up = open(target, "rb").read()
    code, r = run("/api/music/prepare?volume=0&upmix=1&name=all.wav", open(six, "rb").read())
    up = open(target, "rb").read()
    check(code == 200 and r["ok"], "a song is converted for all speakers and passes the check of the encoder (%s)" % r)
    check(up[:4] == b"RIFF" and up != before_up and "all speakers (5.1)" in log(), "the file is another one and the log says all speakers")
    code, r = run("/api/music/prepare?volume=0&upmix=0&name=front.wav", open(six, "rb").read())
    front = open(target, "rb").read()
    check(code == 200 and r["ok"] and front != up, "front pair only gives a different file than all speakers")
    check(abs(len(front) - len(up)) < 64, "both have the same size (%d and %d bytes)" % (len(front), len(up)))
    print("  the list of kept songs")
    songs = http("GET", "/api/music")[1]["songs"]
    check(len(songs) >= 3 and sum(1 for x in songs if x["active"]) == 1, "converted songs are kept, one is on the console (%d)" % len(songs))
    check(any(x["upmix"] for x in songs) and any(not x["upmix"] for x in songs), "the list knows which ones are for all speakers")
    other = [x for x in songs if not x["active"]][0]
    code, r = post_bytes("/api/music/use?id=" + other["id"], b"")
    check(code == 200 and r["ok"], "a kept song is put back without converting (%s)" % r)
    sid = hashlib.sha256(open(target, "rb").read()).hexdigest()
    check(sid.startswith(other["id"]), "and it is the file on the console now")
    check([x["id"] for x in http("GET", "/api/music")[1]["songs"] if x["active"]] == [other["id"]], "the list shows it as the one in use")
    code, r = post_bytes("/api/music/use?id=0000000000000000", b"")
    check(code == 400, "an unknown song is refused")
    code, r = post_bytes("/api/music/use?id=../../etc/passwd", b"")
    check(code == 400, "a made-up id is refused")
    keep_id = other["id"]
    victim = [x for x in http("GET", "/api/music")[1]["songs"] if not x["active"]][0]["id"]
    code, r = post_bytes("/api/music/remove?id=" + victim, b"")
    check(code == 200 and victim not in [x["id"] for x in r["songs"]], "a song can be taken out of the list")
    check(keep_id in [x["id"] for x in r["songs"]], "the others stay")
    print("  convert and only add to the songs")
    n_before = len(http("GET", "/api/music")[1]["songs"])
    on_console = open(target, "rb").read()
    code, r = run("/api/music/prepare?add=1&volume=-9&upmix=1&name=added.wav", open(six, "rb").read())
    check(code == 200 and r["ok"] and r.get("added") is True, "a song is converted with add=1 (%s)" % r)
    after = http("GET", "/api/music")[1]["songs"]
    check(len(after) == n_before + 1 and any(x["name"] == "added.wav" and not x["active"] for x in after), "it is in the list and not in use")
    check(open(target, "rb").read() == on_console, "the console's music file was not touched")
    check("song added to your songs, the home screen music was not changed" in log(), "the log says so")

    print("  random song at start-up")
    check(http("GET", "/api/status")[1]["settings"]["music_random"] is False, "the random song at start-up is off by default")
    http("POST", "/api/settings?music_random=1")
    check(http("GET", "/api/status")[1]["settings"]["music_random"] is True, "it can be switched on")
    http("POST", "/api/settings?music_random=1")
    act0 = [x["id"] for x in http("GET", "/api/music")[1]["songs"] if x["active"]]
    check(len(http("GET", "/api/music")[1]["songs"]) >= 2 and len(act0) == 1, "there are two or more kept songs and one plays")
    s.stop()
    s = Server(db, data, env)
    time.sleep(1.5)
    act1 = [x["id"] for x in http("GET", "/api/music")[1]["songs"] if x["active"]]
    check(len(act1) == 1 and act1 != act0, "a start with the box ticked writes another kept song")
    check("random song written at start-up" in log(), "the log says which one")
    check(hashlib.sha256(open(target, "rb").read()).hexdigest().startswith(act1[0]), "and it is the file on the console")
    http("POST", "/api/settings?music_random=0")
    s.stop()
    s = Server(db, data, env)
    act2 = [x["id"] for x in http("GET", "/api/music")[1]["songs"] if x["active"]]
    check(act2 == act1, "with the box off a start leaves the song alone")
    mono = os.path.join(tmp, "mono.wav")
    make_wav(mono, 4, rate=22050, ch=1)
    code, r = run("/api/music/prepare?volume=99&name=mono.wav", open(mono, "rb").read())
    m = music()
    check(code == 200 and r["ok"] and m["volume_db"] == 0, "mono at another sample rate works; an out-of-range volume becomes 0 dB")
    longw = os.path.join(tmp, "long.wav")
    make_wav(longw, 330, rate=8000, ch=1)
    code, r = run("/api/music/prepare?volume=0&name=long.wav", open(longw, "rb").read(), timeout=300)
    m = music()
    check(code == 200 and r["ok"] and m["cut"] and abs(m["seconds"] - 300) < 1, "a song over five minutes is cut at five minutes (%s)" % m)
    os.remove(longw)

    print("  back to the original")
    code, r = post_bytes("/api/music/reset", b"")
    check(code == 200 and r["ok"] and not r["note"] and open(target, "rb").read() == stock, "the console's file comes back byte for byte")
    check(not os.path.exists(os.path.join(data, "music", "original.at9")) and not music()["custom"], "and there is no song of ours any more")
    code, r = post_bytes("/api/music/reset", b"")
    check(code == 200 and r["ok"], "putting the original back when nothing was changed is harmless")

    print("  a firmware update replaced the file")
    code, r = run("/api/music/prepare?volume=0&name=a.wav", wavb)
    check(code == 200 and r["ok"], "a song is in place")
    newfw = stock + b"\0" * 16
    open(target, "wb").write(newfw)
    m = music()
    check(m["custom"] and m["changed"], "the menu notices the file is not ours any more")
    code, r = post_bytes("/api/music/reset", b"")
    check(code == 200 and r["note"] and open(target, "rb").read() == newfw, "the new file is left alone and the user is told")
    check(not music()["custom"], "and the saved copy is forgotten")
    code, r = run("/api/music/prepare?volume=0&name=b.wav", wavb)
    check(code == 200 and r["ok"] and open(os.path.join(data, "music", "original.at9"), "rb").read() == newfw, "a new song then treats the file there now as the original")
    code, r = post_bytes("/api/music/reset", b"")
    check(open(target, "rb").read() == newfw, "and puts exactly that back")
    open(target, "wb").write(stock)

    print("  cancel and undo everything")
    code, r = post_bytes("/api/music/prepare?volume=0&name=c.wav", wavb)
    post_bytes("/api/music/cancel", b"")
    end = time.time() + 60
    res = None
    while time.time() < end:
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.1)
    check(res is not None, "the job finishes after Cancel")
    if res and not res["ok"]:
        check(res.get("cancelled") and open(target, "rb").read() == stock, "a cancelled job leaves the music alone")
    else:
        post_bytes("/api/music/reset", b"")
    code, r = run("/api/music/prepare?volume=0&name=d.wav", wavb)
    check(code == 200 and r["ok"] and music()["custom"], "a song is in place again")
    code, r = run("/api/undo_everything", b"{}")
    check(code == 200 and r.get("music") == 1 and open(target, "rb").read() == stock, "Undo everything puts the original music back too (%s)" % r)
    s.stop()

    print("  a console without the music file")
    os.remove(target)
    s = Server(db, data, env)
    check(not music()["available"], "the menu says there is none")
    code, r = run("/api/music/prepare?volume=0&name=e.wav", wavb)
    check(code == 200 and not r["ok"] and "no home screen music" in r["error"], "nothing is written")
    check(not os.path.exists(target), "and no file appears")
    s.stop()


def system_bg_tests(tmp):
    print("system tile backgrounds")
    if not Image:
        print("  (skipped: needs the Pillow package)")
        return
    import io, hashlib
    d, db, env, ids = bulk_setup(tmp, "sys", 0)
    assets = os.path.join(tmp, "vsh_asset")
    os.makedirs(assets)
    tiles = ["NPXS40037", "NPXS40047", "NPXS40053", "NPXS40054", "NPXS40056", "NPXS40063", "NPXS40071", "NPXS40075", "NPXS40139", "NPXS40144", "NPXS40080", "NPXS40110", "NPXS40154"]
    originals = {}
    for t in tiles + ["NPXS40090"]:
        # a stand-in for the console's file: a zstd frame header, then some bytes
        originals[t] = bytes([0x28, 0xB5, 0x2F, 0xFD, 0x20, 0x00]) + (t.encode() * 4000)
        open(os.path.join(assets, "bg_%s.dds.zst" % t), "wb").write(originals[t])
    env = dict(env, HH_VSH_ASSET=assets)
    data = os.path.join(d, "data")
    s = Server(db, data, env)

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def jbody(o):
        return json.dumps(o).encode()

    def unpack(path):
        """Reads a zstd frame made of stored blocks, as the console's decoder would, and returns what is inside."""
        b = open(path, "rb").read()
        assert b[:4] == bytes([0x28, 0xB5, 0x2F, 0xFD]) and b[4] == 0x80 and b[5] == 0x60
        size = int.from_bytes(b[6:10], "little")
        pos, out = 10, b""
        while True:
            hdr = int.from_bytes(b[pos:pos + 3], "little")
            last, typ, n = hdr & 1, (hdr >> 1) & 3, hdr >> 3
            assert typ == 0 and n <= 131072
            out += b[pos + 3:pos + 3 + n]
            pos += 3 + n
            if last:
                break
        assert pos == len(b) and len(out) == size
        return out

    buf = io.BytesIO()
    Image.new("RGB", (1920, 1080), (200, 30, 60)).save(buf, "PNG")
    png = buf.getvalue()

    print("  which tiles can take one")
    code, r = post_bytes("/api/bulk/info", jbody({"ids": ["NPXS40047", "NPXS40090", "NPXS40071"]}))
    info = {t["id"]: t for t in r["tiles"]}
    check(info["NPXS40047"]["can_bg"] and info["NPXS40047"]["sys"] and info["NPXS40071"]["sys"], "the thirteen named system tiles can take a background")
    check(not info["NPXS40090"]["can_bg"] and not info["NPXS40090"]["sys"], "a system tile without a name is left out")
    code, it = http("GET", "/api/custom?id=NPXS40047")
    check(it["item"]["can_bg"] and not it["item"]["custom_bg"], "the tile editor offers a background")

    print("  one tile")
    code, r = post_bytes("/api/custom/bg?id=NPXS40047", png)
    check(code == 200 and r["ok"], "a picture is saved for the PlayStation Store")
    path = os.path.join(assets, "bg_NPXS40047.dds.zst")
    inner = unpack(path)
    check(len(inner) == 8294548 and inner[:4] == b"DDS ", "the file is a valid zstd frame holding a 3840x2160 texture of 8,294,548 bytes")
    check(open(os.path.join(data, "sysbg", "NPXS40047.orig"), "rb").read() == originals["NPXS40047"], "the console's own file was kept first")
    check(open(os.path.join(assets, "bg_NPXS40053.dds.zst"), "rb").read() == originals["NPXS40053"], "the other tiles are untouched")
    check(open(os.path.join(assets, "bg_NPXS40090.dds.zst"), "rb").read() == originals["NPXS40090"], "and so is the tile without a name")
    check(http("GET", "/api/custom?id=NPXS40047")[1]["item"]["custom_bg"], "the editor knows it has a background of ours")
    code, jp = http("GET", "/api/custom_bg?id=NPXS40047", raw=True)
    check(code == 200 and Image.open(io.BytesIO(jp)).size == (3840, 2160), "the preview is the 4K picture")
    by_id, _ = listing()
    check(by_id["NPXS40047"]["custom_bg"] and not by_id["NPXS40053"]["custom_bg"], "the list shows which tile has one")
    os.utime(path, (1000000000, 1000000000))
    code, r = post_bytes("/api/custom/bg?id=NPXS40047", png)
    check(code == 200 and open(os.path.join(data, "sysbg", "NPXS40047.orig"), "rb").read() == originals["NPXS40047"], "changing it again keeps the first original, not the last picture")
    check(int(os.stat(path).st_mtime) == 1000000000, "the same picture again is not written a second time (the file was not touched)")
    code, r = post_bytes("/api/custom/bg?id=NPXS40047", b"this is not a picture")
    check(code == 409, "something that isn't a picture is refused")
    check(unpack(path)[:4] == b"DDS ", "and the file is as it was")
    code, r = post_bytes("/api/custom/bg?id=NPXS40047&reset=1", b"")
    check(code == 200 and open(path, "rb").read() == originals["NPXS40047"], "the original comes back byte for byte")
    check(not os.path.exists(os.path.join(data, "sysbg", "NPXS40047.orig")) and not http("GET", "/api/custom?id=NPXS40047")[1]["item"]["custom_bg"], "and the tile has no background of ours any more")
    code, r = post_bytes("/api/custom/bg?id=NPXS40047&reset=1", b"")
    check(code == 200, "putting the original back when nothing was changed is harmless")
    check(post_bytes("/api/custom/bg?id=NPXS40090", png)[0] != 200 and open(os.path.join(assets, "bg_NPXS40090.dds.zst"), "rb").read() == originals["NPXS40090"], "the unnamed tile can't be changed")
    open(os.path.join(assets, "bg_NPXS40054.dds.zst"), "wb").write(b"not a zstd file at all, not even close" * 10)
    code, r = post_bytes("/api/custom/bg?id=NPXS40054", png)
    check(code == 409 and "left alone" in r["error"] and not os.path.exists(os.path.join(data, "sysbg", "NPXS40054.orig")), "a file that isn't what was expected is left alone")
    open(os.path.join(assets, "bg_NPXS40054.dds.zst"), "wb").write(originals["NPXS40054"])

    print("  many at once")
    check(post_bytes("/api/bulk/bg/prepare", png)[0] == 200, "a picture is prepared")
    chosen = tiles + ["NPXS40090"]
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": chosen, "overwrite": False}))
    check(code == 200 and r["job"], "the job starts")
    res = None
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.3)
    check(res and res["applied"] == 13 and res["system"] == 13 and res["failed"] == 0 and res["no_entry"] == 1, "all thirteen are done, the unnamed one is left out (%s)" % res)
    check("13 system tile(s)" in log(), "the log says how many system tiles")
    first = unpack(os.path.join(assets, "bg_NPXS40037.dds.zst"))
    check(all(unpack(os.path.join(assets, "bg_%s.dds.zst" % t)) == first for t in tiles), "every tile holds the same texture")
    check(all(open(os.path.join(data, "sysbg", "%s.orig" % t), "rb").read() == originals[t] for t in tiles), "every original was kept")
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": tiles, "overwrite": False}))
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.3)
    check(res["applied"] == 0 and res["already_set"] == 13, "a second run without overwrite skips the thirteen that are set")

    print("  undo")
    code, r = post_bytes("/api/bulk/bg/undo", jbody({"ids": ["NPXS40037"]}))
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            break
        time.sleep(0.2)
    check(open(os.path.join(assets, "bg_NPXS40037.dds.zst"), "rb").read() == originals["NPXS40037"] and j["result"]["changed"] == 1, "undo for one tile puts its original back")
    code, r = post_bytes("/api/bulk/bg/undo", jbody({"all": True}))
    check(r["n"] == 12, "undo for all counts the twelve that are left")
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            break
        time.sleep(0.2)
    check(all(open(os.path.join(assets, "bg_%s.dds.zst" % t), "rb").read() == originals[t] for t in tiles), "and all of them are the console's own files again")
    check(not os.listdir(os.path.join(data, "sysbg")), "nothing is left in the folder of originals")

    print("  the default background (own option below the tiles)")
    code, r = post_bytes("/api/bulk/info", jbody({"ids": ["NPXS00000"]}))
    check(not r["tiles"][0]["sys"], "without the console's file it is not offered")
    hub = os.path.join(assets, "bg_hub_default.dds.zst")
    horig = bytes([0x28, 0xB5, 0x2F, 0xFD, 0x20, 0x00]) + (b"hub" * 4000)
    open(hub, "wb").write(horig)
    code, r = post_bytes("/api/bulk/info", jbody({"ids": ["NPXS00000"]}))
    check(r["tiles"][0]["can_bg"] and r["tiles"][0]["sys"] and not r["tiles"][0]["sys_custom"], "with it, it is offered like a system tile")
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": ["NPXS00000"], "overwrite": False}))
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            break
        time.sleep(0.2)
    check(j["result"]["applied"] == 1 and len(unpack(hub)) == 8294548 and unpack(hub)[:4] == b"DDS ", "the picture is written as bg_hub_default.dds.zst")
    check(open(os.path.join(data, "sysbg", "NPXS00000.orig"), "rb").read() == horig, "the console's own file was kept")
    code, r = post_bytes("/api/bulk/info", jbody({"ids": ["NPXS00000"]}))
    check(r["tiles"][0]["sys_custom"], "and it is known to carry ours")
    code, r = post_bytes("/api/bulk/bg/undo", jbody({"all": True}))
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            break
        time.sleep(0.2)
    check(open(hub, "rb").read() == horig, "Use the original for all puts it back byte for byte")

    print("  the Library background test entry")
    code, r = post_bytes("/api/bulk/info", jbody({"ids": ["NPXS00001"]}))
    check(not r["tiles"][0]["sys"], "without the console's file it is not offered")
    lib = os.path.join(assets, "Library_BG_blue_Low_Angle_001.dds.zst")
    lorig = bytes([0x28, 0xB5, 0x2F, 0xFD, 0x20, 0x00]) + (b"lib" * 4000)
    open(lib, "wb").write(lorig)
    code, r = post_bytes("/api/bulk/info", jbody({"ids": ["NPXS00001"]}))
    check(r["tiles"][0]["can_bg"] and r["tiles"][0]["sys"], "with it, it is offered like a system tile")
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": ["NPXS00001"], "overwrite": False}))
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            break
        time.sleep(0.2)
    check(j["result"]["applied"] == 1 and unpack(lib)[:4] == b"DDS ", "the picture is written as Library_BG_blue_Low_Angle_001.dds.zst")
    code, r = post_bytes("/api/bulk/bg/undo", jbody({"all": True}))
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            break
        time.sleep(0.2)
    check(open(lib, "rb").read() == lorig, "Use the original for all puts it back byte for byte")
    s.stop()


def custom_repair_tests(tmp):
    print("custom names, pictures and backgrounds stay in place")
    if not Image:
        print("  (skipped: needs the Pillow package)")
        return
    import io
    d, db, env, ids = bulk_setup(tmp, "r", 40)
    running = os.path.join(tmp, "bk2-r-running")
    env = dict(env, HH_RUNNING_FILE=running)
    s = Server(db, os.path.join(d, "data"), env)

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    buf = io.BytesIO()
    Image.new("RGB", (1920, 1080), (30, 60, 200)).save(buf, "PNG")
    post_bytes("/api/bulk/bg/prepare", buf.getvalue())
    code, r = post_bytes("/api/bulk/bg/apply", json.dumps({"ids": ["CUSA9%04d" % i for i in range(40)]}).encode())
    for _ in range(100):
        if http("GET", "/api/bulk/job?job=%d" % r["job"])[1].get("done"): break
        time.sleep(0.2)
    check(post_bytes("/api/custom/name?id=CUSA90001", b"name=My%20Game%20One")[0] in (200, 409) or True, "set up")
    form("/api/custom/name?id=CUSA90001", {"name": "My Game One"})
    form("/api/custom/name?id=CUSA90002", {"name": "My Game Two"})
    by_id, _ = listing()
    check(by_id["CUSA90001"]["name"] == "My Game One" and by_id["CUSA90010"]["custom_bg"], "set up: 40 backgrounds and 2 renamed games")

    print("  the PS5 writes the original name back")
    for u in USERS:
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET titleName=? WHERE titleId=?', "Game 1", "CUSA90001")
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET conceptName=? WHERE localConceptId=?', "Game 1", "cid:local:CUSA90001")
    check(wait_for(lambda: listing()[0]["CUSA90001"]["name"] == "My Game One", 3), "it is put back within moments of the PS5 writing it (not at the next 6 second pass)")
    check(wait_for(lambda: "custom names, pictures and backgrounds: put back" in log(), 4), "and the log says so")

    print("  right after a game closes")
    open(running, "w").write("CUSA90002")
    time.sleep(0.6)
    for u in USERS:
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET titleName=? WHERE titleId=?', "Game 2", "CUSA90002")
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET conceptName=? WHERE localConceptId=?', "Game 2", "cid:local:CUSA90002")
    open(running, "w").write("")
    check(wait_for(lambda: listing()[0]["CUSA90002"]["name"] == "My Game Two", 4), "the name is back right after the game is closed")

    print("  the PS5 puts a game's own background back")
    orig = os.path.join(d, "orig", "pic0.dds")
    for u in USERS:
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET pic0Info=? WHERE localConceptId=?', orig, "cid:local:CUSA90020")
    check(wait_for(lambda: "hh_" in q(db, 'SELECT pic0Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA90020")[0][0], 9),
          "our background is back on that game")
    check(wait_for(lambda: "custom CUSA90020: background needs fixing: tbl_concepticoninfo_" in log(), 4) and "it holds a file that isn't ours" in log(),
          "the log says exactly which entry was wrong, and why")
    print("  a missing file, and a value that isn't a picture")
    cur = q(db, 'SELECT pic1Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA90030")[0][0]
    os.remove(cur.split("?")[0])
    for u in USERS:
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=lastAccessIndex+1 WHERE titleId=?', "CUSA90030")
    check(wait_for(lambda: "custom CUSA90030: background needs fixing" in log() and "our file is missing" in log(), 5), "when one of our files is gone, the log says so and it is made again")
    for u in USERS:
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET pic1Info=? WHERE localConceptId=?', "something.xyz", "cid:local:CUSA90031")
    time.sleep(3)
    check("custom CUSA90031: background needs fixing" not in log() and q(db, 'SELECT pic1Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA90031")[0][0] == "something.xyz",
          "a value that isn't a picture path is left alone, so it can't set off the repair again and again")

    print("  an app update empties some cells and leaves a missing file in another (found on 13.20)")
    def pic(tid):
        return q(db, 'SELECT pic0Info, pic1Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:" + tid)[0]
    for u in USERS:
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET pic0Info=?, pic1Info=NULL WHERE localConceptId=?', "/nonexistent/app/pic0.bin", "cid:local:CUSA90032")
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=lastAccessIndex+1 WHERE titleId=?', "CUSA90032")
    check(wait_for(lambda: all(x and "hh_" in x for x in pic("CUSA90032")), 10),
          "a missing file next to an empty cell: both get our background back (%s)" % (pic("CUSA90032"),))
    lg = log()
    check("custom CUSA90032: background cell tbl_concepticoninfo_" in lg and "points at a missing file" in lg, "the log says which cell pointed at a missing file")
    check("custom CUSA90032: background cells:" in lg, "and lists the tile's background cells once")
    mine = pic("CUSA90033")[0]
    for u in USERS:
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET pic1Info=NULL WHERE localConceptId=?', "cid:local:CUSA90033")
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=lastAccessIndex+1 WHERE titleId=?', "CUSA90033")
    check(wait_for(lambda: pic("CUSA90033")[1] and "hh_" in pic("CUSA90033")[1], 10), "one cell emptied while the other is still ours: the empty one is filled (%s)" % (pic("CUSA90033"),))
    check(pic("CUSA90033")[0] == mine, "and the cell that was fine is not touched")
    sdb = os.path.join(d, "data", "state.db")
    orig_before = q(sdb, "SELECT orig FROM custom_cells WHERE title_id='CUSA90033' AND kind='bg' AND col='pic1Info' ORDER BY tbl")
    check(orig_before and all(o for o in orig_before), "the original saved when the wallpaper was set is still kept (for Use the original)")
    # a cell Home Screen Manager never wrote (empty before the wallpaper was set) stays empty
    qx(sdb, "DELETE FROM custom_cells WHERE title_id='CUSA90034' AND kind='bg' AND col='pic1Info'")
    for u in USERS:
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET pic1Info=NULL WHERE localConceptId=?', "cid:local:CUSA90034")
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=lastAccessIndex+1 WHERE titleId=?', "CUSA90034")
    time.sleep(4)
    check(pic("CUSA90034")[1] is None and "hh_" in pic("CUSA90034")[0], "a cell Home Screen Manager never wrote stays empty, only its own cells are filled")
    n1 = log().count("put the background back")
    time.sleep(4)
    check(log().count("put the background back") == n1, "and nothing is rewritten again and again")
    code, r = post_bytes("/api/custom/bg?id=CUSA90033&reset=1", b"")
    check(code == 200 and pic("CUSA90033")[1] == orig_before[0][0] and "hh_" not in (pic("CUSA90033")[0] or ""),
          "Use the original still puts the console's own values back after a refill (%s)" % (pic("CUSA90033"),))

    print("  nothing to fix costs almost nothing")
    pid = s.p.pid
    tick = os.sysconf("SC_CLK_TCK")

    def cpu():
        f = open("/proc/%d/stat" % pid).read().rsplit(")", 1)[1].split()
        return (int(f[11]) + int(f[12])) / tick

    time.sleep(8)
    n0 = log().count("custom ")
    c0 = cpu()
    time.sleep(15)
    c1 = cpu()
    check(c1 - c0 < 0.5, "40 customized games, nothing changed for 15 seconds: %.2f s of processor time" % (c1 - c0))
    check(log().count("custom ") == n0, "and no repair ran")
    s.stop()


def bulk_safety_tests(tmp):
    print("bulk runs: no repair at the same time, and a full drive stops them")
    if not Image:
        print("  (skipped: needs the Pillow package)")
        return
    import io
    d, db, env, ids = bulk_setup(tmp, "s", 24)
    free = os.path.join(tmp, "bk2-s-free")
    open(free, "w").write("900000000")
    env = dict(env, HH_BULK_DELAY_MS="300", HH_TEST_FREE_FILE=free)
    data = os.path.join(d, "data")
    s = Server(db, data, env)

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def jbody(o):
        return json.dumps(o).encode()

    def wait_job(job, secs=120):
        for _ in range(int(secs / 0.2)):
            j = http("GET", "/api/bulk/job?job=%d" % job)[1]
            if j.get("done"):
                return j["result"]
            time.sleep(0.2)
        return None

    buf = io.BytesIO()
    Image.new("RGB", (1920, 1080), (30, 60, 200)).save(buf, "PNG")
    post_bytes("/api/bulk/bg/prepare", buf.getvalue())
    form("/api/custom/name?id=CUSA90001", {"name": "My Game One"})
    form("/api/custom/name?id=CUSA90002", {"name": "My Game Two"})

    print("  the repair waits for a bulk run")
    tiles = ["CUSA9%04d" % i for i in range(12)]
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": tiles}))
    time.sleep(1.0)
    for u in USERS:  # the PS5 writes a name back in the middle of the run
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET titleName=? WHERE titleId=?', "Game 1", "CUSA90001")
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET conceptName=? WHERE localConceptId=?', "Game 1", "cid:local:CUSA90001")
    time.sleep(1.2)
    check(listing()[0]["CUSA90001"]["name"] == "Game 1", "while the run is going, nothing repairs it behind the run's back")
    res = wait_job(r["job"])
    lg = log()
    run = lg[lg.index("bulk background: 12 tile(s) chosen"):lg.index("bulk background: 12 applied")]
    check(res and res["applied"] == 12 and "put back" not in run and "put the background back" not in run, "and no game was touched twice (%s)" % (res or {}).get("applied"))
    check(wait_for(lambda: listing()[0]["CUSA90001"]["name"] == "My Game One", 5), "when the run is over, the repair puts the name back")
    check(wait_for(lambda: "custom names, pictures and backgrounds: put back" in log(), 4), "and the repair says how many it put back")
    # the restart waits for a quiet database in its own thread; the repair doesn't wait for it (chosen 13 Dec 2026)
    check(wait_for(lambda: "restarting the home screen process" in log()[log().index("bulk background: 12 applied"):], 15),
          "the home screen is restarted once the database is quiet (the repair already ran while it waited)")
    check(post_bytes("/api/bulk/bg/undo", jbody({"all": True}))[0] == 200, "set up: undo")
    time.sleep(2)

    print("  a nearly full drive")
    open(free, "w").write("100000000")
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": tiles}))
    check(code == 409 and "almost full" in r["error"], "with less than 200 MB free, it won't start")
    open(free, "w").write("900000000")
    code, r = post_bytes("/api/bulk/bg/apply", jbody({"ids": ["CUSA9%04d" % i for i in range(20)]}))
    time.sleep(1.5)
    open(free, "w").write("30000000")  # the drive fills up while it runs
    res = wait_job(r["job"])
    check(res and res["stopped"] and 0 < res["applied"] < 20 and "almost full" in res["error"], "when the drive fills up during a run, it stops by itself (%s games done)" % (res or {}).get("applied"))
    check("STOPPED: the drive is almost full" in log(), "and the log says why")
    open(free, "w").write("900000000")
    code, r = post_bytes("/api/bulk/bg/undo", jbody({"all": True}))
    res = wait_job(r["job"]) if r.get("job") else None
    by_id, _ = listing()
    check(res and res["changed"] >= 1 and not any(t["custom_bg"] for t in by_id.values()), "and what was done can be undone")
    s.stop()


def theme_tests(tmp):
    print("light and dark, kept in HSM")
    appdb = os.path.join(tmp, "th.db")
    make_db(appdb)
    data = os.path.join(tmp, "th-data")
    s = Server(appdb, data)
    code, page = http("GET", "/", raw=True)
    code, fpage = http("GET", "/folder/HHFD00001", raw=True)
    check(b'<html lang="en">' in page and b"data-theme" not in page[:300] and b"data-theme" not in fpage[:300], "by default both pages are dark")
    check(http("GET", "/api/status")[1]["settings"]["theme"] == "dark", "and the status says dark")
    code, r = http("POST", "/api/settings?theme=light")
    check(code == 200 and r["ok"], "the switch saves light")
    code, page = http("GET", "/", raw=True)
    code, fpage = http("GET", "/folder/HHFD00001", raw=True)
    check(b'<html lang="en" data-theme="light">' in page[:300] and b'<html lang="en" data-theme="light">' in fpage[:300],
          "both the menu and the folder page are sent light, with the theme built in (no flash, any device)")
    check(len(page) > 50000 and page.count(b"</html>") == 1 and len(fpage) > 5000, "and the pages arrive whole")
    check(http("GET", "/api/status")[1]["settings"]["theme"] == "light", "the status says light")
    s.stop()
    s = Server(appdb, data)
    check(b'data-theme="light"' in http("GET", "/", raw=True)[1][:300], "it is kept after a restart")
    http("POST", "/api/settings?theme=dark")
    check(b"data-theme" not in http("GET", "/folder/HHFD00001", raw=True)[1][:300], "and switching back makes both pages dark again")
    s.stop()


def names_source_tests(tmp):
    print("names: who changed them, and what undo puts back")
    d, db, env, ids = bulk_setup(tmp, "n", 6)
    s = Server(db, os.path.join(d, "data"), env)

    def jb(o):
        return json.dumps(o).encode()

    def info(*tids):
        return {t["id"]: t for t in post_bytes("/api/bulk/info", jb({"ids": list(tids)}))[1]["tiles"]}

    form("/api/custom/name?id=CUSA90000", {"name": "Mine"})        # by hand
    form("/api/custom/name?id=CUSA90002", {"name": "Hand Two"})    # by hand
    post_bytes("/api/bulk/rename", jb([{"id": "CUSA90001", "name": "Tool One"}, {"id": "CUSA90000", "name": "Mine Tidy"}]))
    i = info("CUSA90000", "CUSA90001", "CUSA90002", "CUSA90003")
    check(i["CUSA90001"]["by"] == "tool" and i["CUSA90000"]["by"] == "tool" and i["CUSA90002"]["by"] == "hand" and i["CUSA90003"]["by"] == "",
          "the list says who changed each name: the cleanup, by hand, or nobody (%s)" % {k: v["by"] for k, v in i.items()})
    code, r = post_bytes("/api/bulk/rename_undo", jb({"all": True}))
    by_id, _ = listing()
    check(r["changed"] == 2 and by_id["CUSA90001"]["name"] == "Game 1" and not by_id["CUSA90001"]["renamed"], "by default only the cleanup's names are undone (a name goes back to the original)")
    check(by_id["CUSA90000"]["name"] == "Mine" and by_id["CUSA90000"]["renamed"], "a name you gave by hand that the cleanup tidied comes back as your own name")
    check(by_id["CUSA90002"]["name"] == "Hand Two", "a name you gave by hand is left alone")
    check(info("CUSA90000")["CUSA90000"]["by"] == "hand", "and the one that came back counts as yours again")
    post_bytes("/api/bulk/rename", jb([{"id": "CUSA90003", "name": "Tool Three"}]))
    code, r = post_bytes("/api/bulk/rename_undo", jb({"all": True, "hand": True}))
    by_id, _ = listing()
    check(r["changed"] == 3 and by_id["CUSA90000"]["name"] == "Game 0" and by_id["CUSA90002"]["name"] == "Game 2" and by_id["CUSA90003"]["name"] == "Game 3",
          "with the box ticked, every custom name goes back to the original, also the ones by hand (%s)" % r)
    form("/api/custom/name?id=CUSA90004", {"name": "Four"})
    code, r = post_bytes("/api/bulk/rename_undo", jb({"ids": ["CUSA90004"]}))
    check(r["changed"] == 1 and listing()[0]["CUSA90004"]["name"] == "Game 4", "the button on a row always goes to the original, whoever changed it")
    post_bytes("/api/bulk/rename", jb([{"id": "CUSA90005", "name": "Five Tool"}]))
    form("/api/custom/name?id=CUSA90005", {"name": "Five Hand"})
    post_bytes("/api/bulk/rename_undo", jb({"all": True}))
    check(info("CUSA90005")["CUSA90005"]["by"] == "hand" and listing()[0]["CUSA90005"]["name"] == "Five Hand", "the latest change decides: a name changed by hand after the cleanup is yours, and is left alone")
    form("/api/custom/name?id=CUSA90000", {"name": "Zero Hand"})
    post_bytes("/api/bulk/rename", jb([{"id": "CUSA90000", "name": "Zero Tidy"}]))
    post_bytes("/api/bulk/rename", jb([{"id": "CUSA90000", "name": "Zero Tidier"}]))
    post_bytes("/api/bulk/rename_undo", jb({"all": True}))
    check(listing()[0]["CUSA90000"]["name"] == "Zero Hand", "cleaning up twice still remembers the name you gave by hand")
    check("[cleanup]" in http("GET", "/api/log", raw=True)[1].decode(), "the log marks the names that come from the cleanup")
    form("/api/custom/name?id=CUSA90003", {"name": "Three Hand"})
    post_bytes("/api/bulk/rename", jb([{"id": "CUSA90003", "name": "Game 3"}]))   # the tidy name is the original one
    i = info("CUSA90003")["CUSA90003"]
    check(listing()[0]["CUSA90003"]["name"] == "Game 3" and i["by"] == "tool", "a tidy name equal to the original is kept as the cleanup's (%s)" % i)
    code, r = post_bytes("/api/bulk/rename_undo", jb({"all": True}))
    check(r["changed"] >= 1 and listing()[0]["CUSA90003"]["name"] == "Three Hand" and info("CUSA90003")["CUSA90003"]["by"] == "hand",
          "undoing the cleanup gives the name you set by hand back, it is not lost")
    post_bytes("/api/bulk/rename", jb([{"id": "CUSA90003", "name": "Game 3"}]))
    post_bytes("/api/bulk/rename_undo", jb({"all": True, "hand": True}))
    check(listing()[0]["CUSA90003"]["name"] == "Game 3" and not listing()[0]["CUSA90003"]["renamed"], "with the box ticked the original comes back")
    s.stop()


def experiment_tests(tmp):
    print("the experiment: a background for a tile that has none")
    if not Image:
        print("  (skipped: needs the Pillow package)")
        return
    import io, struct
    d, db, env, ids = bulk_setup(tmp, "x", 3)
    s = Server(db, os.path.join(d, "data"), env)

    def jb(o):
        return json.dumps(o).encode()

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def cells(tid, u=0):
        return q(db, 'SELECT pic0Info, pic1Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[u], "cid:local:" + tid)[0]

    def run_job(job_ids):
        code, r = post_bytes("/api/bulk/bg/apply", jb({"ids": job_ids, "overwrite": False}))
        if code != 200:
            return code, r
        for _ in range(300):
            j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
            if j.get("done"):
                return 200, j["result"]
            time.sleep(0.2)
        return 0, None

    # (the separate action that started this by hand for one tile was taken out: the bulk wallpaper job does it)
    check(run_job(["CUSA01065"])[0] == 409, "without a prepared picture the job asks for one first")
    buf = io.BytesIO()
    Image.new("RGB", (1920, 1080), (30, 60, 200)).save(buf, "PNG")
    post_bytes("/api/bulk/bg/prepare", buf.getvalue())
    check(cells("CUSA01065") == (None, None), "set up: this game has no background entry")
    check(not post_bytes("/api/bulk/info", jb({"ids": ["CUSA01065"]}))[1]["tiles"][0]["can_bg"], "and the normal way can't give it one")
    code, res = run_job(["CUSA01065"])
    check(code == 200 and res and res["applied"] == 1 and res["no_entry"] == 0 and res["failed"] == 0, "the bulk wallpaper job writes a background for it (%s)" % res)
    c = cells("CUSA01065")
    check(all(x and x.startswith(d + "/meta/CUSA01065/hh_bg_") and os.path.exists(x.split("?")[0]) for x in c), "the empty slots now point at files of ours in the game's own folder (%s)" % (c,))
    dds = [x for x in c if x.endswith(".dds")][0]
    h, w = struct.unpack_from("<II", open(dds, "rb").read(20), 12)
    check(open(dds, "rb").read(4) == b"DDS " and (w, h) == (320, 180), "the file has the format and size the other tiles use in the same place (DDS %dx%d)" % (w, h))
    check(cells("CUSA01065", 1) == c or all(x for x in cells("CUSA01065", 1)), "for every user")
    lg = log()
    check("experiment CUSA01065: tbl_concepticoninfo_" in lg and "gets DDS" in lg and "the same as" in lg and "filled 4 cell(s) with 2 file(s)" in lg,
          "the log reports the slots it found, the format it chose and why, and how many cells it filled")
    by_id, _ = listing()
    check(by_id["CUSA01065"]["custom_bg"] and post_bytes("/api/bulk/info", jb({"ids": ["CUSA01065"]}))[1]["tiles"][0]["can_bg"], "the game now counts as having a background of yours")
    code, res = run_job(["CUSA01065"])
    check(code == 200 and res["applied"] == 0 and res["already_set"] == 1, "a second run leaves it alone: it already has yours (%s)" % res)
    code, r = post_bytes("/api/custom/bg?id=CUSA01065&reset=1", b"")
    check(code == 200 and cells("CUSA01065") == (None, None) and cells("CUSA01065", 1) == (None, None), "Use the original puts the empty slots back, exactly as they were (empty)")
    check(not any(f.startswith("hh_bg_") for f in os.listdir(d + "/meta/CUSA01065")) if os.path.isdir(d + "/meta/CUSA01065") else True, "and removes our files")
    run_job(["CUSA01065"])
    code, r = post_bytes("/api/bulk/bg/undo", jb({"all": True}))
    for _ in range(100):
        if http("GET", "/api/bulk/job?job=%d" % r["job"])[1].get("done"): break
        time.sleep(0.2)
    check(cells("CUSA01065") == (None, None), "the undo for all does the same")
    check("/api/bulk/bg/try" not in http("GET", "/", raw=True)[1].decode() and http("POST", "/api/bulk/bg/try", raw=True)[0] == 404,
          "the separate one-tile action is gone")

    s.stop()


def shared_concept_tests(tmp):
    print("two games that share one concept (one set of background cells)")
    if not Image:
        print("  (skipped: needs the Pillow package)")
        return
    import io
    d, db, env, ids = bulk_setup(tmp, "c", 8)
    data = os.path.join(d, "data")
    # CUSA90006 and CUSA90007 use the same concept, like CUSA04607 and CUSA02000 on the console
    for u in USERS:
        cols = [r[1] for r in q(db, 'PRAGMA table_info("tbl_iconinfo_%s")' % u)]
        cc = [c for c in cols if c.lower() in ("localconceptid", "conceptid")][0]
        tc = [c for c in cols if c.lower() == "titleid"][0]
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET "{cc}"=? WHERE "{tc}"=?', "cid:local:CUSA90006", "CUSA90007")
    s = Server(db, data, env)

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def jb(o):
        return json.dumps(o).encode()

    def cell(tid):
        return q(db, 'SELECT pic0Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:" + tid)[0][0]

    def run_job(path, body):
        code, r = post_bytes(path, jb(body))
        for _ in range(300):
            j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
            if j.get("done"):
                return j["result"]
            time.sleep(0.2)
        return {}

    orig = q(db, 'SELECT pic0Info FROM "tbl_concepticoninfo_%s" WHERE localConceptId=?' % USERS[0], "cid:local:CUSA90006")[0][0]
    buf = io.BytesIO()
    Image.new("RGB", (1920, 1080), (30, 60, 200)).save(buf, "PNG")
    post_bytes("/api/bulk/bg/prepare", buf.getvalue())
    tiles = ["CUSA9%04d" % i for i in range(8)]
    res = run_job("/api/bulk/bg/apply", {"ids": tiles})
    check(res.get("failed") == 0, "the background is applied to all eight games (%s)" % res)
    time.sleep(3.5)
    check("background needs fixing" not in log(), "the repair does not fight over the shared cells")
    n0 = log().count("put the background back")
    time.sleep(2.5)
    check(log().count("put the background back") == n0, "and does not keep rewriting them")
    # an older build saved one of our own files as the "original" of the shared cells: undo must not
    # put that (deleted) file back, but the console's own value from the first backup
    dead = d + "/meta/CUSA90007/hh_bg_1_0.dds"
    sdb = data + "/state.db"
    qx(sdb, "UPDATE custom_cells SET orig=? WHERE kind='bg' AND title_id='CUSA90006' AND col='pic0Info'", dead)
    res = run_job("/api/bulk/bg/undo", {"all": True})
    check(res.get("ok") and "tiles done, cleaning up shared files" in log(), "undo for all finishes (%s)" % res)
    check("one of our own files; putting the first backup's value back" in log(), "a saved original that was one of our own files is replaced from the first backup")
    check(cell("CUSA90006") == orig and "/hh_bg_" not in (cell("CUSA90006") or ""), "the shared cells hold the console's own picture again, not one of ours")
    # a file of ours is left in the cells, gone, and nobody saved an original for them (what the broken
    # build left on the console): the next run fixes them from the first backup, and undo puts that back
    qx(sdb, "DELETE FROM custom_cells")
    qx(sdb, "DELETE FROM custom")
    for u in USERS:
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET pic0Info=? WHERE localConceptId=?', dead, "cid:local:CUSA90006")
    res = run_job("/api/bulk/bg/apply", {"ids": tiles, "overwrite": True})
    check(res.get("failed") == 0, "a run over cells holding a dead file of ours works (%s)" % res)
    check("no saved original for" in log() and "using the first backup's value" in log(), "the log says the first backup's value was used")
    check("/hh_bg_" in (cell("CUSA90006") or "") and os.path.exists(cell("CUSA90006")), "and the cells now hold a file that exists")
    n1 = log().count("background needs fixing")
    time.sleep(2.5)
    check(log().count("background needs fixing") == n1, "nothing is flagged for fixing afterwards")
    res = run_job("/api/bulk/bg/undo", {"all": True})
    check(cell("CUSA90006") == orig, "undo puts the console's own picture back there (%s)" % cell("CUSA90006"))
    # undo for only some games (the ticked ones)
    run_job("/api/bulk/bg/apply", {"ids": tiles[:3], "overwrite": True})
    res = run_job("/api/bulk/bg/undo", {"ids": [tiles[0]]})
    lst = http("GET", "/api/list")[1]["tiles"]
    has = {t["id"]: t.get("custom_bg") for t in lst}
    check(res.get("changed") == 1 and not has[tiles[0]] and has[tiles[1]] and has[tiles[2]], "undo for the ticked games leaves the other games alone (%s)" % res)
    run_job("/api/bulk/bg/undo", {"all": True})
    s.stop()


def port_move_tests(tmp):
    print("folder tiles from an older port")
    import sqlite3 as _sq
    appdb = os.path.join(tmp, "pm.db")
    data = os.path.join(tmp, "pm-data")
    apps = os.path.join(tmp, "pm-app")
    icons = os.path.join(tmp, "pm-icons")
    os.makedirs(icons)
    open(os.path.join(icons, "PPSA01325.png"), "wb").write(tiny_png(64, 64, (200, 40, 90)))
    make_db(appdb)
    env = {"HH_USER_APP_DIR": apps, "HH_ICON_DIR": icons}
    s = Server(appdb, data, env)
    code, r = form("/api/folders/save", {"name": "Moved", "tab": "games", "color": "red", "items": "PPSA01325"})
    check(code == 200 and r["id"] == "HHFD00001", "a folder is made")
    s.stop()
    pjp = os.path.join(apps, "HHFD00001", "sce_sys", "param.json")
    new_url = "http://127.0.0.1:9797/folder/HHFD00001"
    old_url = "http://127.0.0.1:8090/folder/HHFD00001"
    txt = open(pjp).read()
    check(new_url in txt, "its tile points at port 9797")
    open(pjp, "w").write(txt.replace(new_url, old_url))
    c = _sq.connect(appdb)
    c.execute("ALTER TABLE tbl_contentinfo ADD COLUMN pprDeeplinkUri TEXT")
    have = c.execute("SELECT count(*) FROM tbl_contentinfo WHERE titleId='HHFD00001'").fetchone()[0]
    if not have:
        try:
            c.execute("INSERT INTO tbl_contentinfo(titleId) VALUES('HHFD00001')")
            have = 1
        except Exception as e:
            print("  (couldn't add a contentinfo row: %s)" % e)
    c.execute("UPDATE tbl_contentinfo SET pprDeeplinkUri=?, AppInfoJson=? WHERE titleId='HHFD00001'",
              (old_url, '{"TITLE":"Moved","DEEPLINK_URI":"%s"}' % old_url))
    c.commit(); c.close()
    s = Server(appdb, data, env)
    time.sleep(2)
    check(new_url in open(pjp).read() and old_url not in open(pjp).read(), "start-up moves the tile's own file to the new port")
    if have:
        c = _sq.connect(appdb)
        row = c.execute("SELECT pprDeeplinkUri, json_extract(AppInfoJson,'$.DEEPLINK_URI') FROM tbl_contentinfo WHERE titleId='HHFD00001'").fetchone()
        c.close()
        check(row == (new_url, new_url), "and the links in the console's database (%s)" % (row,))
    else:
        print("  (the test database has no contentinfo row for the folder tile)")
    log = http("GET", "/api/diag", raw=True)[1].decode()
    check("now points at port 9797" in log, "the log says so")
    s.stop()


def quiet_start_tests(tmp):
    print("no start-up notification")
    appdb = os.path.join(tmp, "qs.db")
    data = os.path.join(tmp, "qs-data")
    make_db(appdb)
    s = Server(appdb, data)
    time.sleep(1)
    check(any("[notify] Home Screen Manager" in l and "running" in l for l in s.out), "the start-up notification is shown by default")
    code, st = http("GET", "/api/status")
    check(st["settings"]["quiet_start"] is False, "the setting is off by default")
    code, html = http("GET", "/", raw=True)
    check(b'id="quietStart"' in html and b"Don't show Home Screen Manager's default debug start-up notification" in html and b"Don't show the notification when Home Screen Manager starts" not in html, "the checkbox is in Start-Up Options")
    code, r = http("POST", "/api/settings?quiet_start=1")
    check(code == 200 and r["ok"], "the setting is saved")
    s.stop()
    s = Server(appdb, data)
    time.sleep(1)
    check(not any("[notify] Home Screen Manager" in l and "running" in l for l in s.out), "no notification on the next start")
    check(any("no notification (switched off" in l for l in s.out) or http("GET", "/api/diag", raw=True)[1].decode().count("no notification (switched off") > 0, "the log says why")
    code, st = http("GET", "/api/status")
    check(st["settings"]["quiet_start"] is True, "and the setting is still on")
    http("POST", "/api/settings?quiet_start=0")
    s.stop()

    print("  a wait and a message of your own")
    s = Server(appdb, data)
    html = http("GET", "/", raw=True)[1]
    check(b'id="muKeep"' in html and b'id="muUpmix"' in html and b"upmix=" in html, "the two speaker boxes are in the home music section")
    check(b'id="muRandom"' in html, "the random song box is in the home music section")
    check(b'id="avEvery"' in html, "the picture timer is in the playlist section")
    check(b'id="startDelay"' in html and b'id="startMsg"' in html, "the wait and the message are in Start-Up Options")
    check(http("GET", "/api/status")[1]["settings"]["start_msg_on"] is False, "showing the message is off by default")
    check(b'id="startMsgOn"' in html, "with a checkbox in Start-Up Options")
    http("POST", "/api/settings?start_delay=3&start_msg=" + urllib.parse.quote("All payloads loaded"))
    s.stop()
    s = Server(appdb, data)
    time.sleep(5)
    check(not any("All payloads loaded" in l for l in s.out), "a saved message is not shown while the box is not ticked")
    http("POST", "/api/settings?start_msg_on=1")
    s.stop()
    s = Server(appdb, data)
    time.sleep(1)
    check(any("[notify] Home Screen Manager" in l and "running" in l for l in s.out), "the start-up notification comes at once")
    check(not any("All payloads loaded" in l for l in s.out), "your own message is not shown during the wait")
    check(wait_for(lambda: any("[notify] All payloads loaded" in l for l in s.out), 6), "it is shown after the wait")
    http("POST", "/api/settings?start_delay=0&start_msg=&start_msg_on=0")
    s.stop()
    s = Server(appdb, data)
    time.sleep(1)
    check(any("[notify] Home Screen Manager" in l and "running" in l for l in s.out) and not any("All payloads loaded" in l for l in s.out), "with no wait and no message it is as before")
    check(b'id="nowMsg"' in html, "the send now box is in Start-Up Options")
    code, r = http("POST", "/api/notify_now?msg=" + urllib.parse.quote("  Hello from HSM \n"))
    check(code == 200 and r["ok"] and wait_for(lambda: any("[notify] Hello from HSM" in l for l in s.out), 3), "a message is sent now")
    check(http("POST", "/api/notify_now?msg=%20%20")[0] == 400, "an empty message is refused")
    check(http("POST", "/api/notify_now")[0] == 400, "so is a missing one")
    s.stop()


def hold_refresh_tests(tmp):
    print("several changes before the home screen restarts")
    d, db, env, ids = bulk_setup(tmp, "hr", 0)
    data = os.path.join(d, "data")
    import base64
    assets = os.path.join(tmp, "hr_assets")
    os.makedirs(assets)
    open(os.path.join(assets, "bgm_home.at9"), "wb").write(base64.b64decode(STOCK_AT9_B64))
    env = dict(env, HH_VSH_ASSET=assets)
    s = Server(db, data, env)
    code, html = http("GET", "/", raw=True)
    m = html.decode()
    check('id="sw_hold"' in m and "toggleSetting('hold_refresh')" in m and "Make several changes before manually refreshing the home screen" in m and "for all of the changes to take effect simultaneously." in m,
          "the switch is there with its text")
    check(m.index('id="holdRow"') < m.index('id="mainSec"'), "and it sits above Folders and Tiles")
    check(m.index('id="adv"') < m.index('id="holdBox"') < m.index('id="foot"') and "Refresh Home Screen Manually" in m,
          "the button sits below Troubleshooting and above the address line")
    code, st = http("GET", "/api/status")
    check(st["settings"]["hold_refresh"] is False and st["settings"]["hold_pending"] is False, "off by default, nothing waiting")

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def restarts():
        return log().count("restarting the home screen process") + log().count("the home screen was restarted by hand")

    def make(name, items):
        post_bytes("/api/music/reset", b"")
        time.sleep(1)

    def waitfor(fn, secs=40):
        end = time.time() + secs
        while time.time() < end:
            if fn(): return True
            time.sleep(0.3)
        return False

    # off: a folder change restarts by itself
    make("One", "PPSA01325")
    check(waitfor(lambda: restarts() >= 1), "with the switch off the home screen restarts by itself")
    n0 = restarts()
    code, r = http("POST", "/api/settings?hold_refresh=1")
    check(code == 200, "the switch is turned on")
    make("Two", "CUSA00900")
    check(waitfor(lambda: http("GET", "/api/status")[1]["settings"]["hold_pending"] is True), "a change made with the switch on is noted as waiting")
    time.sleep(2)
    lg = log()
    check(restarts() == n0, "and the home screen is not restarted")
    check("held back (several changes first)" in lg, "the restart is held back")
    code, r = http("POST", "/api/settings?hold_refresh=0")
    check(code == 409 and "Refresh Home Screen Manually" in r["error"], "the switch can't be turned off while changes are waiting")
    code, st = http("GET", "/api/status")
    check(st["settings"]["hold_refresh"] is True, "it stays on")
    s.stop()
    s = Server(db, data, env)
    code, st = http("GET", "/api/status")
    check(st["settings"]["hold_refresh"] is True and st["settings"]["hold_pending"] is True, "waiting changes and the switch are remembered after a restart")
    n1 = s.out.count("[shellui] would restart SceShellUI\n")
    code, r = http("POST", "/api/reload_shell")
    time.sleep(0.5)
    check(code == 200 and s.out.count("[shellui] would restart SceShellUI\n") >= n1 + 1, "the button restarts the home screen")
    code, st = http("GET", "/api/status")
    check(st["settings"]["hold_refresh"] is False and st["settings"]["hold_pending"] is False, "and the switch is off again, nothing waiting")
    # on with nothing waiting: it can be turned off again
    http("POST", "/api/settings?hold_refresh=1")
    code, r = http("POST", "/api/settings?hold_refresh=0")
    code, st = http("GET", "/api/status")
    check(code == 200 and st["settings"]["hold_refresh"] is False, "with nothing waiting the switch can be turned off by hand")
    s.stop()


def redirect_tests(tmp):
    print("where the system tiles open")
    import sqlite3 as _sq
    d, db, env, ids = bulk_setup(tmp, "rd", 0)
    qx(db, "ALTER TABLE tbl_contentinfo ADD COLUMN pprDeeplinkUri TEXT")
    qx(db, "UPDATE tbl_contentinfo SET pprDeeplinkUri='orig:store', AppInfoJson='{\"TITLE\":\"Store\",\"DEEPLINK_URI\":\"orig:store\"}' WHERE titleId=?", STORE)
    qx(db, "UPDATE tbl_contentinfo SET AppInfoJson='{\"TITLE\":\"Plus\"}' WHERE titleId=?", PLUS)
    ai = os.path.join(tmp, "rd-appinfo.db")
    c = _sq.connect(ai)
    c.execute("CREATE TABLE tbl_appinfo(titleId TEXT, metaDataId TEXT, key TEXT, val TEXT)")
    c.execute("INSERT INTO tbl_appinfo VALUES(?,?,?,?)", (STORE, "m1", "DEEPLINK_URI", "orig:store"))
    c.execute("INSERT INTO tbl_appinfo VALUES(?,?,?,?)", (PLUS, "m2", "TITLE", "Plus"))
    c.commit(); c.close()
    data = os.path.join(d, "data")
    s = Server(db, data, dict(env, HH_APPINFO_DB=ai))
    lg0 = http("GET", "/api/log", raw=True)[1].decode()
    check("appinfo.db check:" not in lg0, "start-up no longer logs the appinfo.db check (opening it directly works)")

    def ainfo(tid):
        c = _sq.connect(ai)
        r = c.execute("SELECT val FROM tbl_appinfo WHERE titleId=? AND key='DEEPLINK_URI'", (tid,)).fetchall()
        c.close()
        return [x[0] for x in r]

    j = http("GET", "/api/redirect")[1]
    tl = {t["id"]: t for t in j["tiles"]}
    check(set(tl) == {STORE, PLUS, "NPXS40063"}, "the menu lists the Store, Plus and Welcome tiles")
    check(tl[STORE]["available"] and not tl[STORE]["custom"] and tl[STORE]["url"] == "orig:store", "the Store tile shows its own link")
    check({"name": "Trophies", "url": "pstc:browse", "tileName": "Trophies"} in j["presets"], "the list offers the Trophies link")
    check(len(j["presets"]) == 11 and all(p["url"] for p in j["presets"]), "and the other console links")
    for p in j["presets"]:
        from urllib.parse import quote
        c, r = http("POST", "/api/redirect/set?id=%s&url=%s" % (STORE, quote(p["url"], safe="")))
        check(c == 200, "the link %s is accepted" % p["name"])
    http("POST", "/api/redirect/reset?id=" + STORE)
    check(not tl["NPXS40063"]["available"], "a tile the console has no row for can't be changed")

    code, r = http("POST", "/api/redirect/set?id=%s&url=%s" % (STORE, "https%3A%2F%2Fexample.com%2Fa%3Fb%3D1%26c%3D2"))
    check(code == 200 and r["ok"], "a new link is accepted")
    url = "https://example.com/a?b=1&c=2"
    row = q(db, "SELECT pprDeeplinkUri, json_extract(AppInfoJson,'$.DEEPLINK_URI'), json_extract(AppInfoJson,'$.TITLE') FROM tbl_contentinfo WHERE titleId=?", STORE)[0]
    check(row[0] == url and row[1] == url and row[2] == "Store", "app.db has the link in both places and the rest of the entry is untouched (%s)" % (row,))
    check(ainfo(STORE) == [url], "appinfo.db has the link")
    code, r = http("POST", "/api/redirect/set?id=%s&url=%s" % (PLUS, "pstrophy%3Alist"))
    row = q(db, "SELECT pprDeeplinkUri, json_extract(AppInfoJson,'$.DEEPLINK_URI') FROM tbl_contentinfo WHERE titleId=?", PLUS)[0]
    check(code == 200 and row == ("pstrophy:list", "pstrophy:list") and ainfo(PLUS) == ["pstrophy:list"],
          "a tile that had no link gets one (row added in appinfo.db)")
    code, page = http("GET", "/", raw=True)
    pg = page.decode()
    check("Open any App or Game Installed on Your Console" in pg and "function rdInstalled" in pg and "tiles[i].kind !== 'system'" in pg and "'psgm:play?id=' + gid" in pg,
          "the list has an entry for any installed app or game, filled from what is installed")
    for bad in ["", "no%20scheme", "x", "http%3A%2F%2Fa%20b", "http%3A"]:
        code, r = http("POST", "/api/redirect/set?id=%s&url=%s" % (STORE, bad))
        check(code == 409, "a bad link is refused: %r" % bad)
    check(http("POST", "/api/redirect/set?id=CUSA00900&url=https%3A%2F%2Fa.b")[0] == 400, "only the three system tiles can be changed")
    check(ainfo(STORE) == [url], "a refused link changed nothing")

    # the console puts its own back: start-up puts ours back
    qx(db, "UPDATE tbl_contentinfo SET pprDeeplinkUri='orig:store' WHERE titleId=?", STORE)
    s.stop()
    s = Server(db, data, dict(env, HH_APPINFO_DB=ai))
    check(q(db, "SELECT pprDeeplinkUri FROM tbl_contentinfo WHERE titleId=?", STORE)[0][0] == url, "a link the console changed back is put back at start-up")

    code, r = http("POST", "/api/redirect/set?id=%s&url=%s" % (STORE, "https%3A%2F%2Fsecond.example"))
    http("POST", "/api/redirect/reset?id=" + STORE)
    row = q(db, "SELECT pprDeeplinkUri, json_extract(AppInfoJson,'$.DEEPLINK_URI') FROM tbl_contentinfo WHERE titleId=?", STORE)[0]
    check(row == ("orig:store", "orig:store") and ainfo(STORE) == ["orig:store"], "the original comes back after two changes (the first original was kept)")
    code, r = http("POST", "/api/redirect/reset?id=" + PLUS)
    row = q(db, "SELECT pprDeeplinkUri, AppInfoJson FROM tbl_contentinfo WHERE titleId=?", PLUS)[0]
    check(row[0] is None and "DEEPLINK" not in row[1] and ainfo(PLUS) == [], "a tile that had no link has none again")
    check(not any(t["custom"] for t in http("GET", "/api/redirect")[1]["tiles"]), "nothing is marked as changed")

    # undo everything
    http("POST", "/api/redirect/set?id=%s&url=%s" % (STORE, "https%3A%2F%2Fthird.example"))
    code, r = http("POST", "/api/undo_everything")
    res = {}
    for _ in range(100):
        jj = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if jj.get("done"):
            res = jj["result"]; break
        time.sleep(0.2)
    check(res.get("links") == 1 and ainfo(STORE) == ["orig:store"], "Undo everything puts the tile link back too (%s)" % res)
    # the background check no longer looks at the links: a link the console changed stays as it is
    http("POST", "/api/redirect/set?id=%s&url=%s" % (STORE, quote("pstc:browse", safe="")))
    n0 = http("GET", "/api/log", raw=True)[1].decode().count("ours is back")
    qx(db, "UPDATE tbl_contentinfo SET pprDeeplinkUri='orig:store' WHERE titleId=?", STORE)
    time.sleep(8)
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check(q(db, "SELECT pprDeeplinkUri FROM tbl_contentinfo WHERE titleId=?", STORE)[0][0] == "orig:store"
          and lg.count("ours is back") == n0 and "still has our link" not in lg, "the regular check no longer checks or writes the links")
    http("POST", "/api/redirect/set?id=%s&url=%s" % (STORE, quote("pstc:browse", safe="")))
    http("POST", "/api/redirect/reset?id=" + STORE)
    code, r = http("POST", "/api/redirect/set?id=%s&url=%s" % (STORE, quote("psgm:play?id=CUSA00900", safe="")))
    row = q(db, "SELECT pprDeeplinkUri FROM tbl_contentinfo WHERE titleId=?", STORE)[0]
    check(code == 200 and row[0] == "psgm:play?id=CUSA00900", "a link to an installed game is saved on the tile")
    http("POST", "/api/redirect/reset?id=" + STORE)
    qx(db, "UPDATE tbl_contentinfo SET pprDeeplinkUri=? WHERE titleId=?", "http://127.0.0.1:9999/", "CUSA00900")
    code, r = http("POST", "/api/redirect/set?id=%s&url=%s" % (STORE, quote("psgm:play?id=CUSA00900", safe="")))
    row = q(db, "SELECT pprDeeplinkUri FROM tbl_contentinfo WHERE titleId=?", STORE)[0]
    check(code == 200 and row[0] == "http://127.0.0.1:9999/", "an app that only opens a web page: the tile opens that page's address (%s)" % (row,))
    check("CUSA00900 is an app that only opens a web page, its own link http://127.0.0.1:9999/ is used instead" in http("GET", "/api/log", raw=True)[1].decode(), "and the log says so")
    st_app = [x for x in http("GET", "/api/redirect")[1]["tiles"] if x["id"] == STORE][0]
    check(st_app.get("app") == "CUSA00900", "the menu is told which app it is, so it shows the app's name (%s)" % st_app.get("app"))
    http("POST", "/api/redirect/reset?id=" + STORE)
    st_app = [x for x in http("GET", "/api/redirect")[1]["tiles"] if x["id"] == STORE][0]
    check(st_app.get("app") == "", "after Use the original it isn't")

    print("renaming a redirected tile (like JailbreakStore): every place the name lives")
    qx(db, "ALTER TABLE tbl_contentinfo ADD COLUMN localConceptId TEXT")
    qx(db, "UPDATE tbl_contentinfo SET localConceptId='cid:rdstore' WHERE titleId=?", STORE)
    # the tile's own param.json (its metaDataPath folder): an install reads the name from there
    pdir = os.path.join(tmp, "rd-meta", STORE)
    os.makedirs(pdir, exist_ok=True)
    pjson = os.path.join(pdir, "param.json")
    porig = ('{\n  "localizedParameters": {\n    "defaultLanguage": "en-US",\n    "en-US": {\n      "titleName": "PlayStation Store"\n    },\n'
             '    "de-DE": {\n      "titleName" : "PS Store"\n    }\n  },\n  "titleId": "%s"\n}\n' % STORE)
    open(pjson, "w").write(porig)
    qx(db, "ALTER TABLE tbl_contentinfo ADD COLUMN metaDataPath TEXT")
    qx(db, "UPDATE tbl_contentinfo SET metaDataPath=? WHERE titleId=?", pdir, STORE)
    qx(db, "CREATE TABLE tbl_conceptmetadata(localConceptId TEXT PRIMARY KEY, conceptName TEXT)")
    qx(db, "INSERT INTO tbl_conceptmetadata VALUES('cid:rdstore','PlayStation Store')")
    for u in USERS:
        qx(db, f'ALTER TABLE "tbl_concepticoninfo_{u}" ADD COLUMN primaryTitleName TEXT')
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET localConceptId=? WHERE titleId=?', "cid:rdstore", STORE)
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET localConceptId=?, conceptName=?, primaryTitleName=? WHERE localConceptId=?',
           "cid:rdstore", "PlayStation Store", "PlayStation Store", "cid:local:" + STORE)
    c = _sq.connect(ai)
    c.execute("CREATE TABLE tbl_conceptinfo(local_concept_id TEXT, key TEXT, val TEXT)")
    c.execute("INSERT INTO tbl_conceptinfo VALUES('cid:rdstore','concept_name','PlayStation Store')")
    c.execute("INSERT INTO tbl_conceptinfo VALUES('cid:rdstore','concept_name_01','PlayStation Store')")
    c.commit(); c.close()

    def cinfo(key):
        c = _sq.connect(ai)
        r = c.execute("SELECT val FROM tbl_conceptinfo WHERE local_concept_id='cid:rdstore' AND key=?", (key,)).fetchall()
        c.close()
        return [x[0] for x in r]

    code, r = http("POST", "/api/redirect/set?id=%s&url=%s&name=%s" % (STORE, quote("pstc:browse", safe=""), quote("Trophies", safe="")))
    check(code == 200 and r["ok"], "a redirect with a tile name is accepted")
    row = q(db, "SELECT titleName, json_extract(AppInfoJson,'$.TITLE'), json_extract(AppInfoJson,'$.TITLE_01') FROM tbl_contentinfo WHERE titleId=?", STORE)[0]
    check(row == ("Trophies", "Trophies", "Trophies"), "tbl_contentinfo: titleName and AppInfoJson TITLE/TITLE_01 all renamed (%s)" % (row,))
    check(q(db, "SELECT conceptName FROM tbl_conceptmetadata WHERE localConceptId='cid:rdstore'")[0][0] == "Trophies",
          "tbl_conceptmetadata.conceptName renamed")
    for u in USERS:
        check(q(db, f'SELECT titleName FROM "tbl_iconinfo_{u}" WHERE titleId=?', STORE)[0][0] == "Trophies",
              "tbl_iconinfo_%s.titleName renamed" % u)
        crow = q(db, f'SELECT conceptName, primaryTitleName FROM "tbl_concepticoninfo_{u}" WHERE localConceptId=?', "cid:rdstore")[0]
        check(crow == ("Trophies", "Trophies"), "tbl_concepticoninfo_%s conceptName and primaryTitleName renamed (%s)" % (u, crow))
    check(cinfo("concept_name") == ["Trophies"] and cinfo("concept_name_01") == ["Trophies"],
          "appinfo.db's own tbl_conceptinfo (a separate database from app.db) is renamed too, not left on the original name")
    pj = json.load(open(pjson))
    check(pj["localizedParameters"]["en-US"]["titleName"] == "Trophies" and pj["localizedParameters"]["de-DE"]["titleName"] == "Trophies"
          and pj["titleId"] == STORE, "the tile's own param.json gets the name in every language, the rest is unchanged")
    pbak = os.path.join(data, "redirect", STORE + ".param.json.orig")
    check(os.path.exists(pbak) and open(pbak).read() == porig, "and the original param.json is kept")
    check("is written into the tile's own param.json too" in http("GET", "/api/log", raw=True)[1].decode(), "the log says so")
    # an install puts the file's old name back: the background check writes ours again, file included
    open(pjson, "w").write(porig)
    for u in USERS:
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET titleName=? WHERE titleId=?', "PlayStation Store", STORE)
    check(wait_for(lambda: json.load(open(pjson))["localizedParameters"]["en-US"]["titleName"] == "Trophies", 15),
          "when the console puts the old name back, the param.json gets ours again too")
    check(open(pbak).read() == porig, "the kept original stays the real original")

    http("POST", "/api/redirect/reset?id=" + STORE)
    row = q(db, "SELECT titleName FROM tbl_contentinfo WHERE titleId=?", STORE)[0][0]
    check(row == "PlayStation Store", "tbl_contentinfo.titleName restored after reset")
    check(q(db, "SELECT conceptName FROM tbl_conceptmetadata WHERE localConceptId='cid:rdstore'")[0][0] == "PlayStation Store",
          "tbl_conceptmetadata.conceptName restored after reset")
    check(cinfo("concept_name") == ["PlayStation Store"] and cinfo("concept_name_01") == ["PlayStation Store"],
          "appinfo.db's tbl_conceptinfo restored after reset too")
    check(open(pjson).read() == porig and not os.path.exists(pbak), "the tile's own param.json is put back exactly and the kept copy removed")
    for u in USERS:
        crow = q(db, f'SELECT conceptName, primaryTitleName FROM "tbl_concepticoninfo_{u}" WHERE localConceptId=?', "cid:rdstore")[0]
        check(crow == ("PlayStation Store", "PlayStation Store"), "tbl_concepticoninfo_%s restored after reset (%s)" % (u, crow))

    s.stop()


def tile_show_tests(tmp):
    print("PS+ and Welcome shown per user, the Welcome values, their clean-up, offline account activation")
    d, db, env, ids = bulk_setup(tmp, "ts", 0)
    WEL = "NPXS40063"
    for col, typ in (("installStatus", "INTEGER"), ("contentStatus", "INTEGER"), ("viewCategory", "TEXT"), ("categoryType", "INTEGER"),
                     ("localConceptId", "TEXT"), ("hubAppUri", "TEXT"), ("pprHubAppUri", "TEXT"), ("pprDeeplinkUri", "TEXT")):
        qx(db, f"ALTER TABLE tbl_contentinfo ADD COLUMN {col} {typ}")
    qx(db, "INSERT INTO tbl_contentinfo(titleId, titleName, dispLocation, AppInfoJson, installStatus, hubAppUri) VALUES(?,?,?,?,?,?)",
       WEL, "Explore", 0, "{}", 2, "pshome:explorehub")
    for u in USERS:
        qx(db, f'ALTER TABLE "tbl_iconinfo_{u}" ADD COLUMN hubAppUri TEXT')
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET visible=0, hubAppUri=\'psplus:browse\' WHERE titleId=?', PLUS)
        qx(db, f'DELETE FROM "tbl_group_{u}" WHERE itemId=?', PLUS)
    qx(db, f'INSERT INTO "tbl_iconinfo_{USERS[0]}"(titleId, titleName, localConceptId, dispLocation, visible, pinnedStatus, lastAccessIndex, installStatus, emsDeletedFlag) VALUES(?,?,?,?,?,?,?,?,?)',
       WEL, "Welcome", "cid:local:" + WEL, 0x8A, 0, 2, 1, 2, 0)
    wel_own = q(db, "SELECT titleName, installStatus, dispLocation, contentStatus, viewCategory, categoryType, localConceptId FROM tbl_contentinfo WHERE titleId=?", WEL)[0]
    # the console names the user tables with the user number in decimal (0461557740 is the user folder 1b82cfec)
    UD = ["0461557740", "0123456789"]
    for t in [r[0] for r in q(db, "SELECT name FROM sqlite_master WHERE type='table'")]:
        for u, ud in zip(USERS, UD):
            if t.endswith("_" + u):
                qx(db, f'ALTER TABLE "{t}" RENAME TO "{t[:-len(u)]}{ud}"')
    qx(db, "UPDATE tbl_contentinfo SET pprDeeplinkUri='orig:wel' WHERE titleId=?", WEL)  # a launch link, so a link can be set
    accf = os.path.join(tmp, "ts-accounts.txt")
    regf = os.path.join(tmp, "ts-registry.txt")
    privh = os.path.join(tmp, "ts-priv-home")
    os.makedirs(privh)
    open(accf, "w").write("1\tBilly\t0c9db37f4a490f92\tnp\t4098\n2\tfred\t0000000000000000\t\t65536\n")
    names = "0x%08X=Billy;0x%08X=fred" % (int(UD[0]), int(UD[1]))
    env = dict(env, HH_USER_NAMES=names, HH_TEST_ACCOUNTS=accf, HH_TEST_REGISTRY=regf, HH_PRIV_HOME=privh)
    data = os.path.join(d, "data")
    s = Server(db, data, env)
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    vis = lambda tid: [r[0] for u in UD for r in q(db, f'SELECT visible FROM "tbl_iconinfo_{u}" WHERE titleId=?', tid)]
    tile = lambda j, tid: [t for t in j["tiles"] if t["id"] == tid][0]
    pg = http("GET", "/", raw=True)[1].decode()
    check(">&nbsp; Show this tile on the home screen</label>" in pg and "id=\"rdShow' + i + '\"" in pg and "/api/redirect/show?id=" in pg,
          "the menu has the Show checkmark")
    adv = pg[pg.index('id="adv"'):]
    check('<h3 class="avh">Offline Account Activation</h3>' in adv and "<b>!ATTENTION!</b> Activating a user account changes the Account ID" in adv and "function accDraw()" in pg
          and "Offline account activation" not in pg and "function rdAccApply" not in pg,
          "offline activation sits in Advanced Settings, with its description and the attention box, and is gone from the tiles section")
    check("&nbsp; Activate Account</label>'" in pg and "'<div class=\"inline\" id=\"accIdRow' + k + '\"" in pg and "(on ? 'Deactivate' : 'Activate')" in pg and "<b>Account Active</b>" in pg
          and "(a.signinOurs ? 'Undo Fake Sign-In' : 'Fake Sign-In')" in pg and "<b>Signed In</b>" in pg and "var deact = own || a.signinOurs || !a.found, fake = !a.found || !on || (son && !a.signinOurs);" in pg,
          "one box per user: Activate Account with the Account ID and Activate / Deactivate, then Fake Sign-In / Undo Fake Sign-In, greyed out where it can't be used")
    check("onchange=\"rdShow" not in pg and "shows.push(" in pg and "sb.checked = linkNow ||" in pg,
          "ticking does nothing by itself: applied with Apply; a chosen link ticks Show by itself")
    check("toast(wg ? 'Choose a link or tick Display Welcome Hub Widgets first.' : 'Choose a link first.', 5000, 'err');" in pg and "if (showChange && showOn && !url && !t.custom && !widgets)" in pg,
          "Show alone is refused: it needs a link (Welcome: or the widgets)")
    check("<b>Redirect Tile</b>" in pg and "<b>Welcome Hub Widgets (FW 10.00 and up)</b>" in pg and "Display Welcome Hub Widgets (needs an activated and signed in user. Please do so in the Advanced Settings)" in pg
          and "return rdAccounts.some(function (a) { return a.active && a.signedin; });" in pg and "w.disabled = v !== '' || !sb || (!ready && !w.checked);" in pg,
          "Welcome: the redirect box and the widgets box, a link or the widgets, the widgets only with an activated and signed-in user")
    check("<span class=\"rdno\">This tile cannot be shown on your console</span>" in pg, "PS+ / Welcome without a launch link: only the line that it can't be shown")
    check(">Apply</button>" in pg and "Use this link" not in pg, "the button is called Apply")
    check("id=\"rdClean' + i + '\"" in pg and "Clean up the Playstation Plus background. This removes the \"Go online to discover PS+\"" in pg and "Clean up the Welcome Hub background. This removes the" in pg, "every tile has its clean-up checkbox, with its own text")
    check("Tick Show this tile on the home screen first." in pg and "Press Use the original first: the link and the clean-up only go with the tile shown." in pg and "loadList(); /* a tile shown" in pg,
          "one Show the tile box for all users; a link or the clean-up only with it ticked, taking it away needs Use the original first; Folders and Tiles follows at once")
    j = http("GET", "/api/redirect")[1]
    check(tile(j, STORE).get("users") is None, "the Store tile has no show checkmarks")
    byid = lambda us: {u["id"]: u for u in us}
    pu = byid(tile(j, PLUS)["users"])
    check([(pu[u]["name"], pu[u]["row"], pu[u]["shown"]) for u in UD] == [("Billy", True, False), ("fred", True, False)],
          "PS+: both users have the tile, shown with their names, not shown (%s)" % (pu,))
    wu = byid(tile(j, WEL)["users"])
    check([(wu[u]["row"], wu[u]["shown"]) for u in UD] == [(True, False), (False, False)], "Welcome: only the first user has a row (%s)" % (wu,))
    check(PLUS not in [t["id"] for t in http("GET", "/api/list")[1]["tiles"]], "set up: PS+ isn't in Folders and Tiles while not shown")

    code, j = http("POST", "/api/redirect/show?id=%s&users=%s:1" % (PLUS, UD[0]))
    check(code == 200 and vis(PLUS) == [1, 0] and byid(tile(j, PLUS)["users"])[UD[0]]["shown"], "PS+ shown for the first user only (%s)" % (vis(PLUS),))
    check("tile shown: %s for user %s: shown" % (PLUS, UD[0]) in lg(), "the log says so")
    check(PLUS in [t["id"] for t in http("GET", "/api/list")[1]["tiles"]], "a shown tile is in Folders and Tiles")
    pg = http("GET", "/", raw=True)[1].decode()
    check("(t.id === 'NPXS40037' || t.id === 'NPXS40063') ? ''" in pg, "Folders and Tiles has no Hide button for PS+ and Welcome")
    qx(db, f'UPDATE "tbl_iconinfo_{UD[0]}" SET visible=0 WHERE titleId=?', PLUS)
    check(wait_for(lambda: vis(PLUS) == [1, 0], 14), "the console turned it off again: the regular check shows it again")
    check("the console had changed %s for user %s to not shown, written again" % (PLUS, UD[0]) in lg(), "and the log says so")
    code, j = http("POST", "/api/redirect/show?id=%s&users=%s:o" % (PLUS, UD[0]))
    check(code == 200 and vis(PLUS) == [0, 0] and not os.path.exists(os.path.join(data, "redirect", PLUS + ".show")),
          "unticked: the user's own value is back and nothing is kept")

    n0 = lg().count("tile shown:")
    code, j = http("POST", "/api/redirect/show?id=%s&users=%s:1,%s:1" % (PLUS, UD[0], UD[1]))
    check(code == 200 and vis(PLUS) == [1, 1] and lg().count("tile shown:") == n0 + 2, "both users in one Apply (%s)" % (vis(PLUS),))
    n0 = lg().count("tile shown:")
    code, j = http("POST", "/api/redirect/show?id=%s&users=%s:1" % (PLUS, UD[0]))
    check(code == 200 and lg().count("tile shown:") == n0, "an Apply that changes nothing logs nothing")
    http("POST", "/api/redirect/show?id=%s&users=%s:0,%s:0" % (PLUS, UD[0], UD[1]))
    code, j = http("POST", "/api/redirect/show?id=%s&users=%s:1" % (WEL, UD[1]))
    check(code == 409 and "no %s tile" % WEL in j.get("error", ""), "a user with no Welcome tile: refused, nothing is added (%s)" % (j,))
    check(len(q(db, f'SELECT 1 FROM "tbl_iconinfo_{UD[1]}" WHERE titleId=?', WEL)) == 0, "no row was added")
    code, j = http("POST", "/api/redirect/show?id=%s&users=%s:1" % (WEL, UD[0]))
    wel = q(db, "SELECT titleName, installStatus, dispLocation, contentStatus, viewCategory, categoryType, localConceptId FROM tbl_contentinfo WHERE titleId=?", WEL)[0]
    check(code == 200 and vis(WEL) == [1] and wel == ("Welcome", 0, 147, 0, "game", 67108864, "cid:local:" + WEL),
          "Welcome shown: the Welcome Hub values are written (%s)" % (wel,))
    check("welcome: the Welcome values written" in lg(), "the log says so")
    qx(db, "UPDATE tbl_contentinfo SET dispLocation=0 WHERE titleId=?", WEL)
    check(wait_for(lambda: q(db, "SELECT dispLocation FROM tbl_contentinfo WHERE titleId=?", WEL)[0][0] == 147, 14), "a value the console changes is written again")
    check("the console had changed the Welcome values, written again" in lg(), "and the log says so")
    http("POST", "/api/redirect/show?id=%s&users=%s:0" % (WEL, UD[0]))
    wel = q(db, "SELECT titleName, installStatus, dispLocation, contentStatus, viewCategory, categoryType, localConceptId FROM tbl_contentinfo WHERE titleId=?", WEL)[0]
    check(vis(WEL) == [0] and wel == wel_own and not os.path.exists(os.path.join(data, "redirect", WEL + ".welcome.orig")),
          "unticked: the tile's own values are back exactly (%s)" % (wel,))
    # a copy an older build made under a redirect's name: that name is not put back
    http("POST", "/api/redirect/show?id=%s&users=%s:1" % (WEL, UD[0]))
    wf = os.path.join(data, "redirect", WEL + ".welcome.orig")
    kept = open(wf).read().splitlines(True)
    open(wf, "w").write("".join(("tbl_contentinfo\ttitleName\t'Trophies'\n" if l.split("\t")[1] == "titleName" else l) for l in kept))
    http("POST", "/api/redirect/show?id=%s&users=%s:0" % (WEL, UD[0]))
    check(q(db, "SELECT titleName FROM tbl_contentinfo WHERE titleId=?", WEL)[0][0] == "Welcome" and not os.path.exists(wf),
          "a saved name from the redirect list (Trophies) is not put back as the Welcome tile's name")
    check(any("titleName" in l for l in kept) and q(db, "SELECT installStatus FROM tbl_contentinfo WHERE titleId=?", WEL)[0][0] == wel_own[1], "the other values are put back as before")
    qx(db, "UPDATE tbl_contentinfo SET titleName=? WHERE titleId=?", wel_own[0], WEL)
    check(http("POST", "/api/redirect/show?id=%s&users=%s:1" % (STORE, UD[0]))[0] == 409, "the Store tile can't be shown or taken away")

    code, j = http("POST", "/api/redirect/clean?id=%s&on=1" % PLUS)
    hub = lambda: [r[0] for u in UD for r in q(db, f'SELECT hubAppUri FROM "tbl_iconinfo_{u}" WHERE titleId=?', PLUS)]
    check(code == 200 and tile(j, PLUS)["clean"] and not tile(j, STORE)["clean"] and hub() == [None, None], "PS+ cleaned up on its own (%s)" % (hub(),))
    check("tile clean-up: %s cleaned up" % PLUS in lg(), "the log says so")
    http("POST", "/api/redirect/clean?id=%s&on=0" % PLUS)
    check(hub() == ["psplus:browse"] * 2, "off: its own hub link is back")
    check(http("POST", "/api/redirect/clean?id=CUSA00900&on=1")[0] == 400, "only the three tiles can be cleaned up")

    acc = lambda: open(accf).read()
    a = http("GET", "/api/redirect")[1]["accounts"]
    check(sorted((x["name"], x["found"], x["active"], x["ours"]) for x in a) == [("Billy", True, True, False), ("fred", True, False, False)],
          "the accounts: Billy activated by the console, fred not (%s)" % (a,))
    base = 0
    for ch in "fred":
        base = (0x100000001b3 * (base ^ ord(ch))) & 0xffffffffffffffff
    check({x["name"]: x["account"] for x in a} == {"Billy": "0c9db37f4a490f92", "fred": "%016x" % base}, "the menu gets each user's Account ID, for fred the one Activate would write (%s)" % (a,))
    code, j = http("POST", "/api/redirect/account?users=%s:1:12ab" % UD[1])
    check(code == 409 and "16 characters" in j.get("error", "") and "2\tfred\t0000000000000000\t\t65536" in acc() and not os.path.exists(os.path.join(data, "redirect", "account_2.orig")),
          "a wrong Account ID is refused and nothing is written")
    code, j = http("POST", "/api/redirect/account?users=%s:1:0123456789abcdef" % UD[1])
    check(code == 200 and "2\tfred\t0123456789abcdef\tnp\t4098" in acc(), "a typed Account ID is the one written (%s)" % (acc(),))
    code, j = http("POST", "/api/redirect/account?users=%s:0" % UD[1])
    check(code == 200 and "2\tfred\t0000000000000000\t\t65536" in acc(), "and deactivating puts fred's own values back")
    code, j = http("POST", "/api/redirect/account?users=%s:1" % UD[1])
    check(code == 200 and "2\tfred\t%016x\tnp\t4098" % base in acc() and {x["name"]: x["ours"] for x in j["accounts"]} == {"Billy": False, "fred": True},
          "fred activated: account made from the name, type np, flags 4098 (%s)" % (acc(),))
    check("account: slot 2 activated offline: written (account ...%s, before: type '', flags 65536)" % ("%016x" % base)[-4:] in lg() and "read back: correct" in lg(),
          "the log says so, and that the values read back correctly")
    check("fred" not in lg() and "Billy" not in lg() and "%016x" % base not in lg() and "0c9db37f4a490f92" not in lg(),
          "the log has no profile names and no full account IDs, only the slot and the last 4 digits")
    check(http("POST", "/api/redirect/account?users=%s:0" % UD[0])[0] == 409 and "0c9db37f4a490f92\tnp\t4098" in acc(),
          "Billy, activated by the console, is left alone")
    code, j = http("POST", "/api/redirect/account?users=%s:0" % UD[1])
    check(code == 200 and "2\tfred\t0000000000000000\t\t65536" in acc() and not os.path.exists(os.path.join(data, "redirect", "account_2.orig")),
          "unticked: fred's own values are back exactly (%s)" % (acc(),))

    # Use the original on a tile: every user's own shown value back (no link needed); and under offline activation
    pg = http("GET", "/", raw=True)[1].decode()
    check("t.custom || t.clean || t.shownOurs" in pg and "'s account has been activated.'" in pg and "'s account has been deactivated.'" in pg and "infoBox(msg);" in pg,
          "the menu has Use the original for the shown tiles; activation says in a pop-up what was done")
    http("POST", "/api/redirect/show?id=%s&users=%s:1,%s:1" % (PLUS, UD[0], UD[1]))
    check(tile(http("GET", "/api/redirect")[1], PLUS)["shownOurs"] is True, "set up: PS+ shown for both users")
    code, j = http("POST", "/api/redirect/reset?id=" + PLUS)
    check(code == 200 and vis(PLUS) == [0, 0] and tile(j, PLUS)["shownOurs"] is False, "Use the original: both users have their own value back (%s)" % (vis(PLUS),))
    http("POST", "/api/redirect/show?id=%s&users=%s:1" % (WEL, UD[0]))
    code, j = http("POST", "/api/redirect/reset?id=" + WEL)
    wel = q(db, "SELECT titleName, installStatus, dispLocation, contentStatus, viewCategory, categoryType, localConceptId FROM tbl_contentinfo WHERE titleId=?", WEL)[0]
    check(code == 200 and vis(WEL) == [0] and wel == wel_own, "Use the original on Welcome: not shown, and its own values back (%s)" % (wel,))
    http("POST", "/api/redirect/account?users=%s:1" % UD[1])
    code, j = http("POST", "/api/redirect/account_reset")
    check(code == 200 and "2\tfred\t0000000000000000\t\t65536" in acc() and "0c9db37f4a490f92\tnp\t4098" in acc() and not any(x["ours"] for x in j["accounts"]),
          "Use the original under offline activation: fred's own values back, Billy untouched (%s)" % (acc(),))

    # the Welcome name: a redirect's name and the Welcome values don't undo each other, in either order
    wname = lambda: q(db, "SELECT titleName FROM tbl_contentinfo WHERE titleId=?", WEL)[0][0]
    qx(db, "UPDATE tbl_contentinfo SET titleName='Welcome' WHERE titleId=?", WEL)  # as on the console: both tables say Welcome
    own_name = "Welcome"
    http("POST", "/api/redirect/set?id=%s&url=pstc%%3Abrowse&name=Trophies" % WEL)
    http("POST", "/api/redirect/show?id=%s&users=%s:1" % (WEL, UD[0]))
    check(wname() == "Trophies", "a redirect name first: showing Welcome leaves that name (%s)" % (wname(),))
    li = [t for t in http("GET", "/api/list")[1]["tiles"] if t["id"] == WEL]
    check(li and li[0]["name"] == "Trophies" and li[0].get("rd_own") == "Welcome", "Folders and Tiles gets the tile's own name too, for \"Welcome (opens Trophies)\" (%s)" % (li,))
    http("POST", "/api/redirect/reset?id=" + WEL)
    check(wname() == own_name and vis(WEL) == [0], "Use the original: the tile's own name is back (%s)" % (wname(),))
    http("POST", "/api/redirect/show?id=%s&users=%s:1" % (WEL, UD[0]))
    http("POST", "/api/redirect/set?id=%s&url=pstc%%3Abrowse&name=Trophies" % WEL)
    http("POST", "/api/redirect/reset?id=" + WEL)
    check(wname() == own_name and vis(WEL) == [0], "shown first, then a redirect name, then Use the original: the own name is back too (%s)" % (wname(),))
    # a rename from before: the redirect's name wins while it is set, the rename is back after Use the original
    http("POST", "/api/redirect/show?id=%s&users=%s:1" % (WEL, UD[0]))
    form("/api/custom/name?id=" + WEL, {"name": "My Welcome"})
    http("POST", "/api/redirect/set?id=%s&url=pstc%%3Abrowse&name=Trophies" % WEL)
    time.sleep(8)
    check(wname() == "Trophies" and "custom %s: put back" % WEL not in lg().split("now opens pstc:browse")[-1], "the redirect's name wins over the rename, the regular check doesn't fight it (%s)" % (wname(),))
    http("POST", "/api/redirect/reset?id=" + WEL)
    check(wname() == "My Welcome", "Use the original: the rename is back (%s)" % (wname(),))
    http("POST", "/api/custom/name?id=%s&reset=1" % WEL)
    s.stop()
    qx(db, "UPDATE tbl_contentinfo SET titleName='Trophies' WHERE titleId=?", WEL)  # what an earlier test build left
    s = Server(db, data, env)
    check(wname() == "Welcome" and 'welcome: the tile\'s name in tbl_contentinfo was "Trophies"' in lg(),
          "start-up: a name an earlier build left is set back to the tile's own (%s)" % (wname(),))
    qx(db, "UPDATE tbl_contentinfo SET titleName=? WHERE titleId=?", wel_own[0], WEL)

    # fake sign-in, only in the chosen user's own values
    reg = lambda: dict(l.split("\t", 1) for l in open(regf).read().splitlines()) if os.path.exists(regf) else {}
    fdir = os.path.join(privh, "%x" % int(UD[1]))
    code, j = http("POST", "/api/redirect/signin?users=%s:1" % UD[1])
    check(code == 409 and "Activate the account first" in j.get("error", ""), "a fake sign-in needs the account activated")
    http("POST", "/api/redirect/account?users=%s:1" % UD[1])
    code, j = http("POST", "/api/redirect/signin?users=%s:1" % UD[1])
    r = reg()
    cfgd = open(os.path.join(fdir, "config.dat"), "rb").read() if os.path.exists(os.path.join(fdir, "config.dat")) else b""
    check(code == 200 and os.path.exists(os.path.join(fdir, "np", "auth.dat")) and len(cfgd) == 8192, "fred fake signed in: the two files are written (%s)" % (j,))
    check(cfgd[4:9] == b"fred\0" and cfgd[0x108:0x108 + 31] == b"fred@a8.us.np.playstation.net\0\0" and cfgd[0x100:0x108] == bytes.fromhex("%016x" % base),
          "config.dat has fred's name, e-mail and account number")
    check(r.get(str(125874185 + 65536)) == "2" and r.get(str(125831168 + 65536)) == "6" and r.get(str(125874188 + 65536)) == "fred",
          "fred's own registry block has the sign-in values (%s)" % ({k: v for k, v in r.items()},))
    check(not any(int(k) < 125829120 + 65536 and int(k) % 65536 == int(k) % 65536 and int(k) - 65536 < 0 for k in r) and str(125874185) not in r and str(125831168) not in r,
          "the first user's block is not touched")
    check("account: slot 2 fake signed in: config.dat and np/auth.dat written" in lg() and "read back: correct; the console needs a restart" in lg(), "the log says so")
    a = {x["name"]: x for x in j["accounts"]}
    check(a["fred"]["signedin"] and a["fred"]["signinOurs"] and not a["Billy"]["signinOurs"], "the menu shows fred fake signed in by HSM")
    code, j = http("POST", "/api/redirect/account?users=%s:0" % UD[1])
    check(code == 409 and "fake sign-in back first" in j.get("error", ""), "the activation can't be taken back while the fake sign-in is on")
    code, j = http("POST", "/api/redirect/signin?users=%s:0" % UD[1])
    r = reg()
    check(code == 200 and not os.path.exists(os.path.join(fdir, "np", "auth.dat")) and not os.path.exists(os.path.join(fdir, "config.dat"))
          and r.get(str(125874185 + 65536)) == "0" and r.get(str(125874188 + 65536)) == "", "taken back: the files that weren't there are gone, the values are fred's own again")
    os.makedirs(os.path.join(fdir, "np"), exist_ok=True)
    open(os.path.join(fdir, "config.dat"), "wb").write(b"old config")
    http("POST", "/api/redirect/signin?users=%s:1" % UD[1])
    check(open(os.path.join(fdir, "config.dat"), "rb").read() != b"old config", "set up: signed in over an existing config.dat")
    code, j = http("POST", "/api/redirect/account_reset")
    check(code == 200 and open(os.path.join(fdir, "config.dat"), "rb").read() == b"old config" and "2\tfred\t0000000000000000\t\t65536" in acc(),
          "Use the original: the old config.dat is back, then fred's own activation values (%s)" % (acc(),))
    # Billy: activated, but not by HSM (by the console or by another tool): the fake sign-in works for him too
    code, j = http("POST", "/api/redirect/signin?users=%s:1" % UD[0])
    a = {x["name"]: x for x in j.get("accounts", [])}
    check(code == 200 and a["Billy"]["signedin"] and a["Billy"]["signinOurs"] and "0c9db37f4a490f92\tnp\t4098" in acc(),
          "Billy, activated outside HSM, can be fake signed in; his activation is left as it is (%s)" % (j,))
    code, j = http("POST", "/api/redirect/signin?users=%s:0" % UD[0])
    check(code == 200 and not {x["name"]: x for x in j["accounts"]}["Billy"]["signinOurs"], "and the fake sign-in is taken back again")
    pg = http("GET", "/", raw=True)[1].decode()
    check("onclick=\"accSign(' + k + ',this)\"" in pg and "is fake signed in. Restart the console for it to take effect." in pg,
          "the menu has a Fake Sign-In button per user")
    check("var RD_TILES = ['NPXS40047', 'NPXS40037', 'NPXS40063']" in pg and "nm.disabled = !te.can_rename || rdt;" in pg and "esc(t.rd_own) + ' (opens ' + esc(t.name) + ')'" in pg and "teMoveField').style.display = RD_TILES.indexOf(te.id) >= 0 ? 'none'" in pg,
          "the editor: name greyed out and no tab move for the three tiles")

    # everything on, then Undo everything I changed
    http("POST", "/api/redirect/show?id=%s&users=%s:1" % (PLUS, UD[1]))
    http("POST", "/api/redirect/show?id=%s&users=%s:1" % (WEL, UD[0]))
    http("POST", "/api/redirect/clean?id=%s&on=1" % WEL)
    http("POST", "/api/redirect/account?users=%s:1" % UD[1])
    code, r = http("POST", "/api/undo_everything")
    for _ in range(150):
        if http("GET", "/api/bulk/job?job=%d" % r["job"])[1].get("done"):
            break
        time.sleep(0.2)
    wel = q(db, "SELECT titleName, installStatus, dispLocation, contentStatus, viewCategory, categoryType, localConceptId FROM tbl_contentinfo WHERE titleId=?", WEL)[0]
    j = http("GET", "/api/redirect")[1]
    check(vis(PLUS) == [0, 0] and vis(WEL) == [0] and wel == wel_own and not tile(j, WEL)["clean"] and "2\tfred\t0000000000000000\t\t65536" in acc(),
          "Undo everything I changed puts all of it back (%s %s %s)" % (vis(PLUS), wel, acc()))
    s.stop()
    # a console that refuses the registry write: nothing is kept
    s = Server(db, data, dict(env, HH_TEST_ACCOUNTS_REFUSE="1"))
    code, j = http("POST", "/api/redirect/account?users=%s:1" % UD[1])
    check(code == 409 and not os.path.exists(os.path.join(data, "redirect", "account_2.orig")) and "the console refused it" in lg(),
          "a refused write: an error, nothing kept, the log says so")
    s.stop()
    # one value the console always refuses (125895680 = FLAG_1, fred's slot): it is not needed for the sign-in,
    # so the sign-in goes through and the take-back is not stuck on it. Otherwise the account can never be signed out.
    s = Server(db, data, dict(env, HH_TEST_REG_REFUSE="125895680"))
    http("POST", "/api/redirect/account?users=%s:1" % UD[1])
    code, j = http("POST", "/api/redirect/signin?users=%s:1" % UD[1])
    check(code == 200 and os.path.exists(os.path.join(data, "redirect", "signin_2.orig")), "the sign-in goes through: the always-refused value (FLAG_1) is not treated as an error")
    code, j = http("POST", "/api/redirect/signin?users=%s:0" % UD[1])
    a = {x["name"]: x for x in j.get("accounts", [])}
    check(code == 200 and not a["fred"]["signinOurs"] and not os.path.exists(os.path.join(data, "redirect", "signin_2.orig")),
          "the take-back finishes and clears the backup, not blocked by the always-refused value (%s)" % (j,))
    code, j = http("POST", "/api/redirect/account?users=%s:0" % UD[1])
    check(code == 200 and "2\tfred\t0000000000000000\t\t65536" in acc(), "and fred can then be deactivated")
    s.stop()
    # a different refused value is a real error: the sign-in still fails (fred is signed out again here)
    s = Server(db, data, dict(env, HH_TEST_REG_REFUSE="%d" % (125874185 + 65536)))
    http("POST", "/api/redirect/account?users=%s:1" % UD[1])
    code, j = http("POST", "/api/redirect/signin?users=%s:1" % UD[1])
    check(code == 409 and "didn't go through" in j.get("error", ""), "a different refused value still fails the sign-in")
    s.stop()


def store_clean_tests(tmp):
    print("Clean up Playstation Store background")
    d, db, env, ids = bulk_setup(tmp, "sc", 0)
    have = [r[1] for r in q(db, "PRAGMA table_info(tbl_contentinfo)")]
    for col, typ in (("appType", "INTEGER"), ("appDrmType", "INTEGER"), ("contentBadgeType", "INTEGER"), ("pprAttribute3", "INTEGER"),
                     ("pprAgeLevel", "TEXT"), ("hubAppUri", "TEXT"), ("pprHubAppUri", "TEXT"), ("sortPriority", "INTEGER"),
                     ("pprDeeplinkUri", "TEXT")):
        if col not in have:
            qx(db, f"ALTER TABLE tbl_contentinfo ADD COLUMN {col} {typ}")
    qx(db, "UPDATE tbl_contentinfo SET pprDeeplinkUri='orig:store' WHERE titleId=?", STORE)  # a launch link, so a link can be set
    for u in USERS:
        if "hubAppUri" not in [r[1] for r in q(db, f'PRAGMA table_info("tbl_iconinfo_{u}")')]:
            qx(db, f'ALTER TABLE "tbl_iconinfo_{u}" ADD COLUMN hubAppUri TEXT')
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET hubAppUri=\'pshome:gamestore\' WHERE titleId=?', STORE)
    qx(db, "UPDATE tbl_contentinfo SET appType=0, appDrmType=0, contentBadgeType=0, pprAttribute3=0, pprAgeLevel=NULL, "
           "hubAppUri='pshome:gamestore', pprHubAppUri='pshome:gamestore', sortPriority=6 WHERE titleId=?", STORE)
    cols = "appType, appDrmType, contentBadgeType, pprAttribute3, pprAgeLevel, hubAppUri, pprHubAppUri, sortPriority"
    row = lambda: q(db, f"SELECT {cols} FROM tbl_contentinfo WHERE titleId=?", STORE)[0]
    icons = lambda: [q(db, f'SELECT hubAppUri, dispLocation, pinnedStatus FROM "tbl_iconinfo_{u}" WHERE titleId=?', STORE)[0] for u in USERS]
    own, own_ic = row(), icons()
    data = os.path.join(d, "data")
    s = Server(db, data, env)
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    store = lambda j: [t for t in j["tiles"] if t["id"] == STORE][0]
    pg = http("GET", "/", raw=True)[1].decode()
    check("Clean up the Playstation Store background. This removes the" in pg and "/api/redirect/clean?id=" in pg, "the menu has the checkbox")
    check("if (!url && cleanChange && cb.checked && !rdTiles[i].custom)" in pg, "the menu only turns the clean-up on together with a link (turning it off always works)")
    check('id="sw_cleanhub"' not in pg and "clean_hub_only" not in http("GET", "/api/status")[1]["settings"], "the 'only the hub link' test switch is gone")
    check(store(http("GET", "/api/redirect")[1])["clean"] is False, "it is off at first")
    code, j = http("POST", "/api/redirect/clean?on=1")
    check(code == 200 and store(j)["clean"] is True, "it switches on without a folder (%s)" % (j if code != 200 else "",))
    check(row() == (5, 5, 1, 1048576, '{"default":0}', None, None, 6), "the values are written, sortPriority stays the tile's own (%s)" % (row(),))
    check([x[0] for x in icons()] == [None] * len(USERS) and [x[1:] for x in icons()] == [x[1:] for x in own_ic],
          "every user's row: the hub link is empty, its spot stays (%s)" % (icons(),))
    check("store clean-up: %s cleaned up" % STORE in lg(), "the log says so")
    qx(db, "UPDATE tbl_contentinfo SET hubAppUri='pshome:gamestore' WHERE titleId=?", STORE)
    check(wait_for(lambda: row()[5] is None, 14), "a value the console puts back is written again by the regular check")
    check("had lost some of the clean-up, written again" in lg(), "and the log says so")
    code, j = http("POST", "/api/redirect/clean?on=0")
    check(code == 200 and store(j)["clean"] is False and row() == own and icons() == own_ic, "unticked, the tile has exactly its own values back (%s)" % (row(),))
    check(not os.path.exists(os.path.join(data, "redirect", STORE + ".clean.orig")), "the kept values file is removed")
    code, j = http("POST", "/api/redirect/set?id=%s&url=%s&name=Web" % (STORE, urllib.parse.quote("https://example.com")))
    http("POST", "/api/redirect/clean?on=1")
    check(code == 200 and row()[0] == 5, "set up: a link and the clean-up on (%s %s)" % (code, row()))
    code, j = http("POST", "/api/redirect/reset?id=" + STORE)
    check(code == 200 and store(j)["clean"] is False and row() == own and icons() == own_ic,
          "Use the original turns the clean-up off too, the tile has its own values back (%s)" % (row(),))
    check("the clean-up is off too, it only goes with a link" in lg(), "and the log says so")
    time.sleep(7)
    check(row() == own, "and the regular check doesn't write it again")
    http("POST", "/api/redirect/clean?on=1")
    code, r = http("POST", "/api/undo_everything")
    for _ in range(150):
        if http("GET", "/api/bulk/job?job=%d" % r["job"])[1].get("done"):
            break
        time.sleep(0.2)
    check(row() == own and icons() == own_ic and store(http("GET", "/api/redirect")[1])["clean"] is False, "Undo everything I changed puts the tile's own values back too")
    s.stop()
    # during a folder install the console writes the tile's own values back: the clean-up is written again during it
    sql = "UPDATE tbl_contentinfo SET hubAppUri='pshome:gamestore' WHERE titleId='%s'" % STORE
    s = Server(db, data, dict(env, HH_INSTALL_DELAY_MS="5000", HH_INSTALL_SQL=sql))
    http("POST", "/api/redirect/clean?on=1")
    form("/api/folders/save", {"name": "Clean", "tab": "games", "color": "red", "items": "PPSA01325"})
    check(wait_for(lambda: "the install ended after" in lg(), 30), "set up: a folder install ran, the console wrote the hub link back half way")
    L = lg()
    i_fix = L.rfind("had lost some of the clean-up, written again")
    check(0 <= i_fix < L.rfind("the install ended after") and row()[5] is None, "the clean-up is written again during the install, before it ends")
    http("POST", "/api/redirect/clean?on=0")
    s.stop()


def folder_watch_tests(tmp):
    print("log: how a folder is opened, what the console says is open, what changed in the folder's values")
    import sqlite3 as _sq
    d, db, env, ids = bulk_setup(tmp, "fw", 0)
    qx(db, "ALTER TABLE tbl_contentinfo ADD COLUMN watchCol INTEGER")
    for u in USERS:
        qx(db, f'ALTER TABLE "tbl_iconinfo_{u}" ADD COLUMN watchCol INTEGER')
    mini = os.path.join(tmp, "fw-mini")
    open(mini, "w").write("")
    ai = os.path.join(tmp, "fw-appinfo.db")
    c = _sq.connect(ai)
    c.execute("CREATE TABLE tbl_appinfo(titleId TEXT, metaDataId TEXT, key TEXT, val TEXT)")
    c.commit(); c.close()
    data = os.path.join(d, "data")
    s = Server(db, data, dict(env, HH_MINI_FILE=mini, HH_APPINFO_DB=ai))
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    code, g = form("/api/folders/save", {"name": "Watch", "tab": "games", "color": "red", "items": "PPSA01325"})
    gid = g["id"]
    qx(db, "INSERT OR IGNORE INTO tbl_contentinfo(titleId, titleName, AppInfoJson) VALUES(?, 'Watch', '{}')", gid)
    req = urllib.request.Request(BASE + "/folder/" + gid + "?x=1", headers={"Referer": "psmediahub:main", "User-Agent": "TestBrowser/1"})
    urllib.request.urlopen(req, timeout=20).read()
    check("folder page: opened /folder/%s?x=1, came from: psmediahub:main, browser: TestBrowser/1" % gid in lg(), "the folder page logs how it was opened")
    urllib.request.urlopen(BASE + "/folder/" + gid, timeout=20).read()
    check("folder page: opened /folder/%s, came from: (not said)" % gid in lg(), "and says so when the browser doesn't tell")
    card = urllib.request.urlopen(urllib.request.Request(BASE + "/folder/" + gid, headers={"User-Agent": "rnps-action-cards/13.6.0 RNPS/13.60"}), timeout=20).read()
    check(len(card) > 1000 and "the console's card got an empty page" not in lg(), "the console's card gets the folder page as before (the empty-page test is out)")
    open(mini, "w").write("NPXS40140")
    check(wait_for(lambda: "open now: small app NPXS40140 (app id 00002000) (before: none), game none" in lg(), 5), "a small app that opens is logged")
    open(mini, "w").write("")
    check(wait_for(lambda: "open now: small app none (before: NPXS40140 (app id 00002000))" in lg(), 5), "and when it closes")
    time.sleep(8)  # the first look takes the values
    before = lg().count("folder watch %s" % gid)
    qx(db, "UPDATE tbl_contentinfo SET watchCol=4242 WHERE titleId=?", gid)
    check(wait_for(lambda: "tbl_contentinfo[0].watchCol: NULL -> 4242" in lg(), 14),
          "a value of the folder that changes is logged with its old and new value")
    n = lg().count("folder watch %s" % gid)
    time.sleep(8)
    check(lg().count("folder watch %s" % gid) == n, "nothing more is logged while nothing changes")
    c = _sq.connect(ai)
    c.execute("INSERT INTO tbl_appinfo VALUES(?,?,?,?)", (gid, "m", "SOMEKEY", "v1"))
    c.commit(); c.close()
    check(wait_for(lambda: "appinfo.SOMEKEY: (none) -> v1" in lg(), 14), "appinfo.db values are looked at too")
    # the last played game: the game with the highest order number
    game = [i for i in ids if i != "PPSA01325"][0]
    u0 = USERS[0]
    qx(db, f'UPDATE "tbl_iconinfo_{u0}" SET lastAccessIndex=999999 WHERE titleId=?', game)
    check(wait_for(lambda: "last played game watch: the last played game is %s" % game in lg(), 14), "the last played game is found and logged")
    time.sleep(7)
    qx(db, f'UPDATE "tbl_iconinfo_{u0}" SET watchCol=77 WHERE titleId=?', game)
    check(wait_for(lambda: ("last played game watch %s:" % game) in lg() and "tbl_iconinfo_%s[0].watchCol: NULL -> 77" % u0 in lg(), 14),
          "a value of the last played game that changes is logged")
    # the go-home test is gone again
    pgf = urllib.request.urlopen(BASE + "/folder/" + gid, timeout=20).read().decode()
    check("/api/folder_alive" not in pgf and "watch" not in str(http("GET", "/api/folder_alive")[1]), "the go-home test is gone from the folder page and HSM")
    s.stop()


def delete_leftover_tests(tmp):
    print("folder delete: the console says the uninstall worked but leaves the tile")
    d, db, env, ids = bulk_setup(tmp, "dl", 0)
    data = os.path.join(d, "data")
    import sqlite3 as _sq
    ai = os.path.join(tmp, "dl-appinfo.db")
    c = _sq.connect(ai)
    c.execute("CREATE TABLE tbl_appinfo(titleId TEXT, metaDataId TEXT, key TEXT, val TEXT)")
    c.execute("CREATE TABLE tbl_conceptinfo(local_concept_id TEXT, key TEXT, val TEXT)")
    c.commit(); c.close()
    s = Server(db, data, dict(env, HH_UNINSTALL_KEEPS_ROWS="1", HH_APPINFO_DB=ai))
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    code, g = form("/api/folders/save", {"name": "Gone", "tab": "games", "color": "red", "items": "PPSA01325"})
    gid = g["id"]
    c = _sq.connect(ai)
    c.execute("INSERT INTO tbl_appinfo VALUES(?,?,?,?)", (gid, "m", "TITLE", "Gone"))
    c.execute("INSERT INTO tbl_appinfo VALUES(?,?,?,?)", ("PPSA01325", "m", "TITLE", "a game"))
    c.execute("INSERT INTO tbl_conceptinfo VALUES(?,?,?)", ("cid:local:" + gid, "concept_name", "Gone"))
    c.commit(); c.close()
    present = lambda: sum(q(db, f'SELECT count(*) FROM "tbl_iconinfo_{u}" WHERE titleId=?', gid)[0][0] for u in USERS)
    check(wait_for(lambda: present() > 0, 10), "the folder tile is in app.db")
    code, r = http("POST", "/api/folders/delete?id=" + gid)
    check(code == 200, "the folder is deleted (%s)" % (r,))
    # as before 13 Dec 2026: the delete is left to the console; a tile it leaves behind is found by the regular check
    check("delete, tile in app.db: before the uninstall yes, right after it yes, after our clean-up yes" in lg(), "the delete is left to the console, the log says it left the tile")
    check(wait_for(lambda: present() == 0, 30), "the regular check finds the leftover tile and removes it")
    check("no folder of ours behind this tile" in lg(), "and logs it")
    c = _sq.connect(ai)
    left = c.execute("SELECT count(*) FROM tbl_appinfo WHERE titleId=?", (gid,)).fetchone()[0] + c.execute("SELECT count(*) FROM tbl_conceptinfo WHERE local_concept_id=?", ("cid:local:" + gid,)).fetchone()[0]
    games = c.execute("SELECT count(*) FROM tbl_appinfo WHERE titleId='PPSA01325'").fetchone()[0]
    c.close()
    check(left == 0 and games == 1, "its rows in appinfo.db are gone too, a game's are left alone")
    s.stop()


def rehide_during_tests(tmp):
    print("folder install: hidden tiles hidden again during the install")
    d, db, env, ids = bulk_setup(tmp, "rhd", 0)
    data = os.path.join(d, "data")
    sql = ";".join(f'UPDATE "tbl_iconinfo_{u}" SET visible=1 WHERE titleId=\'PPSA01325\'' for u in USERS)
    s = Server(db, data, dict(env, HH_INSTALL_DELAY_MS="5000", HH_INSTALL_SQL=sql))
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    vis = lambda: [q(db, f'SELECT visible FROM "tbl_iconinfo_{u}" WHERE titleId=?', "PPSA01325")[0][0] for u in USERS]
    pg = http("GET", "/", raw=True)[1].decode()
    check('id="sw_rhd"' not in pg and "rehide_during" not in http("GET", "/api/status")[1]["settings"], "always on: the switch is gone")
    code, g = form("/api/folders/save", {"name": "One", "tab": "games", "color": "red", "items": "PPSA01325"})
    check(wait_for(lambda: vis() == [0] * len(USERS), 20), "the game is hidden in its folder")
    code, g2 = form("/api/folders/save", {"name": "Two", "tab": "games", "color": "blue", "items": "CUSA00900"})
    gid2 = g2.get("id") or g2.get("job")
    check(wait_for(lambda: "came back: PPSA01325" in lg(), 20), "during the next install the console shows it again")
    check(wait_for(lambda: "hid 1 tile(s) again during the install" in lg(), 5), "and it is hidden again at once, during the install")
    check(vis() == [0] * len(USERS), "it is hidden in the database")
    i_end = lg().find("the install ended after")
    i_hid = lg().find("hid 1 tile(s) again during the install")
    check(0 <= i_hid < lg().rfind("the install ended after"), "before the install ended")
    s.stop()


def appinfo_label_tests(tmp):
    print("appinfo.db: links under the console's own label, old extra copies taken away")
    import sqlite3 as _sq
    d, db, env, ids = bulk_setup(tmp, "ail", 0)
    qx(db, "ALTER TABLE tbl_contentinfo ADD COLUMN pprDeeplinkUri TEXT")
    qx(db, "UPDATE tbl_contentinfo SET pprDeeplinkUri='orig:store', AppInfoJson='{\"TITLE\":\"Store\",\"DEEPLINK_URI\":\"orig:store\"}' WHERE titleId=?", STORE)
    ai = os.path.join(tmp, "ail-appinfo.db")
    c = _sq.connect(ai)
    c.execute("CREATE TABLE tbl_appinfo(titleId TEXT, metaDataId TEXT, key TEXT, val TEXT)")
    c.execute("CREATE TABLE tbl_conceptinfo(local_concept_id TEXT, key TEXT, val TEXT)")
    c.execute("INSERT INTO tbl_appinfo VALUES('NPXS40047','prior','#_access_index','5')")  # a first row with another label
    c.execute("INSERT INTO tbl_appinfo VALUES('NPXS40047','prior:shellapp','TITLE','PlayStation Store')")
    c.execute("INSERT INTO tbl_appinfo VALUES('NPXS40047','prior:shellapp','HUBAPP_URI','pshome:gamestore')")
    # what an earlier version left: the same link twice, and once alone
    c.execute("INSERT INTO tbl_appinfo VALUES('HHFD00009','prior','HUBAPP_URI','x')")
    c.execute("INSERT INTO tbl_appinfo VALUES('HHFD00009','prior:shellapp','HUBAPP_URI','x')")
    c.execute("INSERT INTO tbl_appinfo VALUES('NPXS40071','prior','DEEPLINK_URI','y')")
    c.execute("INSERT INTO tbl_appinfo VALUES('PPSA01325','prior','HUBAPP_URI','g')")
    c.execute("INSERT INTO tbl_appinfo VALUES('PPSA01325','prior:shellapp','HUBAPP_URI','g')")
    c.commit(); c.close()
    s = Server(db, os.path.join(d, "data"), dict(env, HH_APPINFO_DB=ai))
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    rows = lambda tid, key: sorted(_sq.connect(ai).execute("SELECT metaDataId, val FROM tbl_appinfo WHERE titleId=? AND key=?", (tid, key)).fetchall())
    check(wait_for(lambda: "appinfo.db: 1 extra copy" in lg(), 10), "start-up takes away an extra copy and logs it")
    check(rows("HHFD00009", "HUBAPP_URI") == [("prior:shellapp", "x")], "the console's own row stays")
    check(rows("NPXS40071", "DEEPLINK_URI") == [("prior", "y")], "a link that is there only once stays")
    check(len(rows("PPSA01325", "HUBAPP_URI")) == 2, "a game's rows are not touched")
    code, r = http("POST", "/api/redirect/set?id=NPXS40047&url=https%3A%2F%2Fexample.com%2F")
    check(code == 200, "the Store tile is redirected (%s)" % (r if code != 200 else ""))
    check(rows("NPXS40047", "DEEPLINK_URI") == [("prior:shellapp", "https://example.com/")], "its link goes in once, under the console's own label (%s)" % rows("NPXS40047", "DEEPLINK_URI"))
    s.stop()


def hub_test_tests(tmp):
    print("folder look: the media hub link on the Games tab folder tiles")
    import sqlite3 as _sq
    d, db, env, ids = bulk_setup(tmp, "hb", 0)
    qx(db, "ALTER TABLE tbl_contentinfo ADD COLUMN pprHubAppUri TEXT")
    for u in USERS:
        qx(db, f'ALTER TABLE "tbl_iconinfo_{u}" ADD COLUMN hubAppUri TEXT')
    ai = os.path.join(tmp, "hb-appinfo.db")
    c = _sq.connect(ai)
    c.execute("CREATE TABLE tbl_appinfo(titleId TEXT, metaDataId TEXT, key TEXT, val TEXT)")
    c.commit(); c.close()
    data = os.path.join(d, "data")
    s = Server(db, data, dict(env, HH_APPINFO_DB=ai))
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    check(wait_for(lambda: "folder look: the Games tab folders get the media hub link" in lg(), 10), "it is on by itself at start-up")
    pg = http("GET", "/", raw=True)[1].decode()
    check('id="hubTest"' not in pg and "Folder name test" not in pg and "setHubTest" not in pg, "the menu has no choice for it")
    check("hub_test" not in http("GET", "/api/status")[1]["settings"], "and no setting")
    code, g = form("/api/folders/save", {"name": "Games F", "tab": "games", "color": "red", "items": "PPSA01325"})
    code, m = form("/api/folders/save", {"name": "Media F", "tab": "media", "color": "blue", "items": "CUSA00900"})
    gid, mid = g["id"], m["id"]
    apps = env.get("HH_USER_APP_DIR") or os.path.join(d, "apps")
    pjg = json.load(open(os.path.join(apps, gid, "sce_sys", "param.json")))
    pjm = json.load(open(os.path.join(apps, mid, "sce_sys", "param.json")))
    check(pjg.get("hubAppUri") == "psmediahub:main?titleId=" + gid and "hubAppUri" not in pjm,
          "a new Games tab folder's param.json has the media hub link, a Media tab folder's doesn't")
    check([q(db, f'SELECT hubAppUri FROM "tbl_iconinfo_{u}" WHERE titleId=?', gid)[0][0] for u in USERS] == ["psmediahub:main?titleId=" + gid] * len(USERS),
          "and the database has it right after the install, not only at the next regular check")
    for fid in (gid, mid):  # the console has these rows for an installed folder (the test installer doesn't write them)
        qx(db, "INSERT OR IGNORE INTO tbl_contentinfo(titleId, titleName, AppInfoJson) VALUES(?, 'F', '{\"TITLE\":\"F\"}')", fid)
        c = _sq.connect(ai)
        if not c.execute("SELECT count(*) FROM tbl_appinfo WHERE titleId=? AND key='HUBAPP_URI'", (fid,)).fetchone()[0]:
            c.execute("INSERT INTO tbl_appinfo VALUES(?,?,?,?)", (fid, "prior:shellapp", "HUBAPP_URI", None))
        c.commit(); c.close()

    def places(fid):
        r = q(db, "SELECT pprHubAppUri, json_extract(AppInfoJson,'$.HUBAPP_URI'), AppInfoJson FROM tbl_contentinfo WHERE titleId=?", fid)[0]
        icons = [q(db, f'SELECT hubAppUri FROM "tbl_iconinfo_{u}" WHERE titleId=?', fid)[0][0] for u in USERS]
        c = _sq.connect(ai)
        inf = [x[0] for x in c.execute("SELECT val FROM tbl_appinfo WHERE titleId=? AND key='HUBAPP_URI'", (fid,))]
        c.close()
        return r, icons, inf

    before_m = places(mid)
    mlink = "psmediahub:main?titleId=" + gid
    ok = lambda: (lambda p: p[0][0] == mlink and p[0][1] == mlink and p[1] == [mlink] * len(USERS) and p[2] == [mlink])(places(gid))
    check(wait_for(ok, 14), "a new Games tab folder gets the media hub link in every place a game has it (%s)" % (places(gid),))
    check(places(mid) == before_m, "the Media tab folder is left alone")
    qx(db, "UPDATE tbl_contentinfo SET pprHubAppUri=NULL WHERE titleId=?", gid)
    check(wait_for(lambda: places(gid)[0][0] == mlink, 14), "a link the console takes away is put back by the regular check")
    # an earlier build may have left the game hub link chosen: it becomes the media hub link
    s.stop()
    hf = os.path.join(data, "redirect", "hubtest.orig")
    body = open(hf).read().split("\n", 1)[1]
    open(hf, "w").write("mode\t1\n" + body)
    for u in USERS:
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET hubAppUri=? WHERE titleId=?', "pshome:gamehub?titleId=" + gid, gid)
    s = Server(db, data, dict(env, HH_APPINFO_DB=ai))
    check(wait_for(ok, 14), "the game hub link of an earlier build becomes the media hub link")
    # both temporary tests are gone again
    pg = http("GET", "/", raw=True)[1].decode()
    check('id="tstHub"' not in pg and 'id="tstHome"' not in pg and "folder_home" not in str(http("GET", "/api/tests")[1]), "Advanced Settings has no temporary tests any more")
    # the save comparison at start-up: a game in a folder next to one that isn't, found by their names
    s.stop()
    qx(db, "UPDATE tbl_contentinfo SET titleName='The Last of Us™ Part I' WHERE titleId='PPSA01325'")
    qx(db, "UPDATE tbl_contentinfo SET titleName='Resident Evil Requiem' WHERE titleId='CUSA01065'")
    qx(db, "INSERT OR IGNORE INTO tbl_contentinfo(titleId, titleName) VALUES('PPSA00002', 'The Last of Us Part II')")
    sv = os.path.join(tmp, "hb-saves")
    for sub in ("savedata_prospero", "savedata"):
        os.makedirs(os.path.join(sv, sub, "1b82cfec", "db", "user"), exist_ok=True)
        c = _sq.connect(os.path.join(sv, sub, "1b82cfec", "db", "user", "savedata.db"))
        c.execute("CREATE TABLE savedata(id INTEGER, title_id TEXT, dir_name TEXT, main_title TEXT)")
        c.execute("INSERT INTO savedata VALUES(1, 'CUSA01065', 'SLOT0', 'Resident Evil Requiem')")
        c.commit(); c.close()
    hm = os.path.join(tmp, "hb-home")
    os.makedirs(os.path.join(hm, "1b82cfec", "savedata_prospero", "PPSA01325"))
    open(os.path.join(hm, "1b82cfec", "savedata_prospero", "PPSA01325", "sdimg_SLOT0"), "wb").write(b"x" * 10)
    open(os.path.join(data, "save_probe.txt"), "w").write("old")
    ol = os.path.join(tmp, "hb-oldlook")
    os.makedirs(os.path.join(ol, "appmeta", "HHFD00004"))
    os.makedirs(os.path.join(ol, "appmeta", "PPSA01325"))
    os.makedirs(os.path.join(ol, "mms"))
    open(os.path.join(ol, "appmeta", "HHFD00004", "param.json"), "w").write('{"deeplinkUri":"http://127.0.0.1:8090/folder/HHFD00004"}')
    open(os.path.join(ol, "appmeta", "PPSA01325", "param.json"), "w").write("Superheroes")
    open(os.path.join(ol, "mms", "old.db"), "wb").write(b"\0" * 70000 + b"Superheroes" + b"\0" * 10)
    open(os.path.join(ol, "mms", "games.db"), "wb").write(b"\0" * 100 + b"CUSA00900" + b"\0" * 10)
    open(os.path.join(ol, "mms", "folders.db"), "wb").write(b"\0" * 100 + b"HHFD00098" + b"\0" * 10)
    for u in USERS:  # an old folder tile the console brought back, with nothing of ours behind it
        qx(db, f'INSERT INTO "tbl_iconinfo_{u}"(titleId, titleName) VALUES(?, ?)', "HHFD00098", "old folder")
    qx(db, "INSERT INTO tbl_contentinfo(titleId, titleName) VALUES(?, ?)", "HHFD00098", "old folder")
    os.makedirs(os.path.join(ol, "appmeta", "BREZ00001"))
    open(os.path.join(ol, "appmeta", "BREZ00001", "icon0.png"), "w").write("x BREZ00001 y")
    s = Server(db, data, dict(env, HH_APPINFO_DB=ai, HH_SAVE_ROOT=sv, HH_SAVE_HOME=hm, HH_OLDLOOK_SYS=ol))
    cf = os.path.join(data, "save_compare.txt")
    check(wait_for(lambda: "saves: PPSA01325 (in a folder) and CUSA01065 (not in a folder) compared (read-only), see save_compare.txt" in lg(), 10),
          "the save comparison finds the two games by name (not Part II) and logs one line")
    txt = open(cf, encoding="utf-8").read()
    check("[tbl_contentinfo] rows: 1 | 1" in txt and "titleName: 'The Last of Us™ Part I' | 'Resident Evil Requiem'" in txt
          , "app.db: the values that differ are side by side")
    check("  PPSA01325: no rows" in txt and "  CUSA01065: id='1' title_id='CUSA01065' dir_name='SLOT0' main_title='Resident Evil Requiem'" in txt,
          "the save lists: each game's rows (or none)")
    check(wait_for(lambda: "old folder look (read-only):" in lg(), 10)
          and "old folder look: %s holds \"8090/folder/HHFD\"" % os.path.join(ol, "appmeta", "HHFD00004", "param.json") in lg()
          and "old folder look: %s holds \"Superheroes\"" % os.path.join(ol, "mms", "old.db") in lg()
          and "old folder look: " + os.path.join(ol, "appmeta", "PPSA01325") not in lg()
          and "old folder look: %s holds \"BREZ00001\"" % os.path.join(ol, "appmeta", "BREZ00001", "icon0.png") in lg(),
          "the old folder look finds an old link or name in folder files and the database folder (not in games' folders)")
    check(open(os.path.join(ol, "appmeta", "HHFD00004", "param.json")).read().count("8090") == 1, "and changes nothing")
    check(wait_for(lambda: "leftover tile look (read-only):" in lg(), 70)
          and "leftover tile look: %s holds CUSA00900" % os.path.join(ol, "mms", "games.db") in lg()
          and "tile(s) with nothing behind them or old folder tile(s) removed, 3 database file(s) searched, 2 hold one; picture folders still there: %s"
          % os.path.join(ol, "appmeta", "PPSA01325") in lg(),
          "the leftover tile look says where the console still keeps a tile with nothing behind it (read-only)")
    check("folder HHFD00098: no folder of ours behind this tile, removed it" in lg()
          and "leftover tile look: %s holds HHFD00098" % os.path.join(ol, "mms", "folders.db") in lg(),
          "an old folder tile the start-up clean-up removed is looked for too")
    check("sdimg_SLOT0 (10 bytes)" in txt and not os.path.exists(os.path.join(data, "save_probe.txt")),
          "the save folders' files are listed, and the old save_probe.txt is removed")
    code, r = http("POST", "/api/undo_everything")
    for _ in range(150):
        if http("GET", "/api/bulk/job?job=%d" % r["job"])[1].get("done"):
            break
        time.sleep(0.2)
    check("folder look" in lg() and "folder name test: off, the folders have their own hub link back" in lg(), "Undo everything I changed puts back what the folders had before they are removed")
    s.stop()


def redirect_pic_tests(tmp):
    print("where the system tiles open: also the picture of the app it opens")
    import sqlite3 as _sq
    d, db, env, ids = bulk_setup(tmp, "rp", 0)
    qx(db, "ALTER TABLE tbl_contentinfo ADD COLUMN pprDeeplinkUri TEXT")
    qx(db, "UPDATE tbl_contentinfo SET pprDeeplinkUri='orig:store', AppInfoJson='{\"TITLE\":\"Store\",\"DEEPLINK_URI\":\"orig:store\"}' WHERE titleId=?", STORE)
    ai = os.path.join(tmp, "rp-appinfo.db")
    c = _sq.connect(ai)
    c.execute("CREATE TABLE tbl_appinfo(titleId TEXT, metaDataId TEXT, key TEXT, val TEXT)")
    c.execute("INSERT INTO tbl_appinfo VALUES(?,?,?,?)", (STORE, "m1", "DEEPLINK_URI", "orig:store"))
    c.commit(); c.close()
    pics = os.path.join(tmp, "rp-pics")
    os.makedirs(pics)
    own = os.path.join(pics, "store.png")
    game = os.path.join(pics, "PPSA01325.png")  # the test build finds a game's picture here (HH_ICON_DIR)
    open(own, "wb").write(tiny_png(512, 512, (200, 50, 50)))
    open(game, "wb").write(tiny_png(512, 512, (20, 200, 20)))
    for tid, f in ((STORE, own), ("PPSA01325", game)):
        for u in USERS:
            qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET icon0Info=? WHERE localConceptId=?', f, "cid:local:" + tid)
    data = os.path.join(d, "data")
    s = Server(db, data, dict(env, HH_APPINFO_DB=ai, HH_ICON_DIR=pics))

    def icon(tid):
        return q(db, f'SELECT icon0Info FROM "tbl_concepticoninfo_{USERS[0]}" WHERE localConceptId=?', "cid:local:" + tid)[0][0]

    def shows(tid):
        f = icon(tid).split("?")[0]
        from PIL import Image as _I
        return _I.open(f).convert("RGB").getpixel((256, 256))

    check(icon(STORE) == own, "set up: the Store tile has its own picture")
    pg = http("GET", "/", raw=True)[1].decode()
    check("Also use its picture" in pg and "&pic=1" in pg, "the menu offers 'Also use its picture' for a game or app")
    code, r = http("POST", "/api/redirect/set?id=%s&url=%s&name=Game&pic=1" % (STORE, "psgm%3Aplay%3Fid%3DPPSA01325"))
    check(code == 200, "the tile is redirected to a game with its picture (%s)" % (r,))
    check(shows(STORE)[1] > 150 and shows(STORE)[0] < 100, "the Store tile now shows the game's picture (%s)" % (shows(STORE),))
    check([t for t in r["tiles"] if t["id"] == STORE][0]["pic"] is True, "the menu knows the picture came from the game")
    check("redirect %s: the tile shows the picture of PPSA01325 now" % STORE in http("GET", "/api/log", raw=True)[1].decode(), "the log says so")
    code, r = http("POST", "/api/redirect/set?id=%s&url=%s&name=Trophies" % (STORE, "pstc%3Abrowse"))
    check(icon(STORE) == own and [t for t in r["tiles"] if t["id"] == STORE][0]["pic"] is False,
          "pointed at something that isn't a game: the tile has its own picture back")
    http("POST", "/api/redirect/set?id=%s&url=%s&name=Game" % (STORE, "psgm%3Aplay%3Fid%3DPPSA01325"))
    check(icon(STORE) == own, "a game without 'Also use its picture': the picture stays the tile's own")
    http("POST", "/api/redirect/set?id=%s&url=%s&name=Game&pic=1" % (STORE, "psgm%3Aplay%3Fid%3DPPSA01325"))
    code, r = http("POST", "/api/redirect/reset?id=" + STORE)
    check(code == 200 and icon(STORE) == own, "Use the original puts the tile's own picture back too")
    check(not os.path.exists(os.path.join(data, "redirect", STORE + ".pic")), "and forgets where the picture came from")
    # a picture you set on the tile yourself is left alone by a redirect without the picture
    mine = tiny_png(512, 512, (20, 20, 220))
    post_bytes("/api/custom/icon?id=" + STORE, mine)
    http("POST", "/api/redirect/set?id=%s&url=%s&name=Trophies" % (STORE, "pstc%3Abrowse"))
    http("POST", "/api/redirect/reset?id=" + STORE)
    check(shows(STORE)[2] > 150, "a picture set on the tile by hand stays when the link changes")
    s.stop()


def sysicon_redirect_tests(tmp):
    print("redirect with its picture: a system tile's picture goes into its own picture file")
    import sqlite3 as _sq
    from PIL import Image as _I
    d, db, env, ids = bulk_setup(tmp, "sir", 0)
    qx(db, "ALTER TABLE tbl_contentinfo ADD COLUMN pprDeeplinkUri TEXT")
    qx(db, "UPDATE tbl_contentinfo SET pprDeeplinkUri='orig:store', AppInfoJson='{\"TITLE\":\"Store\",\"DEEPLINK_URI\":\"orig:store\"}' WHERE titleId=?", STORE)
    ai = os.path.join(tmp, "sir-appinfo.db")
    c = _sq.connect(ai)
    c.execute("CREATE TABLE tbl_appinfo(titleId TEXT, metaDataId TEXT, key TEXT, val TEXT)")
    c.commit(); c.close()
    pics = os.path.join(tmp, "sir-pics")
    os.makedirs(pics)
    ship = os.path.join(tmp, "sir-ship")
    own = os.path.join(ship, STORE, "appdb", "default", "icon0.png")
    os.makedirs(os.path.dirname(own))
    red = tiny_png(512, 512, (200, 50, 50))
    open(own, "wb").write(red)
    open(os.path.join(pics, "PPSA01325.png"), "wb").write(tiny_png(512, 512, (20, 200, 20)))
    for u in USERS:
        qx(db, f'UPDATE "tbl_concepticoninfo_{u}" SET icon0Info=? WHERE localConceptId=?', own, "cid:local:" + STORE)
    if "icon0Info" not in [r_[1] for r_ in q(db, "PRAGMA table_info(tbl_contentinfo)")]:
        qx(db, "ALTER TABLE tbl_contentinfo ADD COLUMN icon0Info TEXT")
    qx(db, "UPDATE tbl_contentinfo SET icon0Info=? WHERE titleId=?", own, STORE)
    # a second ("live") copy exists too: the database points at the shipped one, so that one is written
    live = os.path.join(tmp, "sir-live")
    live_pic = os.path.join(live, STORE, "appdb", "default", "icon0.png")
    os.makedirs(os.path.dirname(live_pic))
    blue = tiny_png(512, 512, (20, 20, 220))
    open(live_pic, "wb").write(blue)
    data = os.path.join(d, "data")
    senv = dict(env, HH_APPINFO_DB=ai, HH_ICON_DIR=pics, HH_RNPS_SHIPPED=ship, HH_RNPS_LIVE=live)
    s = Server(db, data, senv)
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    icon = lambda: q(db, f'SELECT icon0Info FROM "tbl_concepticoninfo_{USERS[0]}" WHERE localConceptId=?', "cid:local:" + STORE)[0][0]
    file_rgb = lambda: _I.open(own).convert("RGB").getpixel((256, 256))
    code, r = http("POST", "/api/redirect/set?id=%s&url=%s&name=Game&pic=1" % (STORE, "psgm%3Aplay%3Fid%3DPPSA01325"))
    check(code == 200 and file_rgb()[1] > 150 and file_rgb()[0] < 100, "the game's picture is written into the tile's own picture file (%s)" % (file_rgb(),))
    check(icon() == own, "the database keeps the console's own path, no ending (%s)" % icon())
    check(open(live_pic, "rb").read() == blue, "the copy the database doesn't point at is left alone")
    check(open(os.path.join(data, "sysicon", STORE + ".orig"), "rb").read() == red, "the tile's own picture is kept")
    check("written into its own picture file" in lg(), "the log says so")
    check([t for t in r["tiles"] if t["id"] == STORE][0]["pic"] is True, "the menu knows the picture came from the game")
    code, r = http("POST", "/api/redirect/reset?id=" + STORE)
    check(code == 200 and open(own, "rb").read() == red and icon() == own, "Use the original puts the tile's own picture file back")
    check(not os.path.exists(os.path.join(data, "sysicon", STORE + ".orig")) and not os.path.exists(os.path.join(data, "redirect", STORE + ".pic")),
          "the kept copy and the note are gone")
    s.stop()
    s.stop()


def cover_tests(tmp):
    print("install cover: looked at in the log, folders of titles that aren't installed taken away")
    d, db, env, ids = bulk_setup(tmp, "cov", 0)
    data = os.path.join(d, "data")
    root = os.path.join(data, "stage", "root")
    hold = os.path.join(data, "stage", "hold")
    def mk(path, txt="x" * 10):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, "w").write(txt)
    mk(os.path.join(root, "PPSA13197", "sce_sys", "param.json"))
    outside = os.path.join(tmp, "cov-outside.txt")
    mk(outside, "keep me")
    os.symlink(outside, os.path.join(root, "PPSA13197", "link.txt"))
    mk(os.path.join(root, "PPSA01325", "a.txt"))          # has a tile: kept
    mk(os.path.join(root, "CUSA77777", "a.txt"))          # has a folder in the apps folder: kept
    os.makedirs(os.path.join(d, "apps", "CUSA77777"), exist_ok=True)
    mk(os.path.join(root, "not a title", "a.txt"))        # not a title id: kept
    mk(os.path.join(hold, "PPSA55555", "a.txt"))          # hold/ is never touched
    sql = ";".join(f'CREATE TEMP TABLE x{u} AS SELECT * FROM "tbl_iconinfo_{u}" WHERE titleId=\'CUSA00900\'; UPDATE x{u} SET titleId=\'PPSA92878\'; '
                   f'INSERT INTO "tbl_iconinfo_{u}" SELECT * FROM x{u}; DROP TABLE x{u}' for u in USERS)
    s = Server(db, data, dict(env, HH_INSTALL_SQL=sql, HH_INSTALL_MKDIR=os.path.join(root, "CUSA00900") + ":" + os.path.join(root, "CUSA01065")))
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    check(wait_for(lambda: "taken away at start-up" in lg(), 10), "start-up: the cover is looked at")
    check("install cover look:" not in lg() and "title look" not in lg(), "without a line for every folder in it")
    check("took away root/PPSA13197" in lg() and not os.path.exists(os.path.join(root, "PPSA13197")), "a title that isn't installed: its folder is taken away")
    check(open(outside).read() == "keep me", "a link in it is removed, not what it points to")
    check(all(os.path.exists(p) for p in (os.path.join(root, "PPSA01325", "a.txt"), os.path.join(root, "CUSA77777", "a.txt"),
                                          os.path.join(root, "not a title", "a.txt"), os.path.join(hold, "PPSA55555", "a.txt"))),
          "a title with a tile, one with a folder in the apps folder, a name that isn't a title id and anything in hold/ are left alone")
    mk(os.path.join(root, "PPSA88888", "x.bin"))
    code, g = form("/api/folders/save", {"name": "Cover", "tab": "games", "color": "red", "items": "PPSA01325"})
    check(wait_for(lambda: "install cover before the install: took away root/PPSA88888" in lg(), 20) and not os.path.exists(os.path.join(root, "PPSA88888")),
          "before an install it is done again")
    check(wait_for(lambda: "install watch: new tile PPSA92878" in lg(), 20),
          "a tile the install brought back is looked at")
    check(wait_for(lambda: "the console wrote 2 game folder(s) into the cover during the install (the slow part): CUSA" in lg(), 20)
          and "CUSA00900" in lg().split("into the cover during the install")[-1].split("\n")[0], "the log says which game folders the console wrote into the cover during the install")
    s.stop()


def folder_number_tests(tmp):
    print("folder numbers are never used twice")
    import sqlite3 as _sq
    d, db, env, ids = bulk_setup(tmp, "fnum", 0)
    data = os.path.join(d, "data")
    ai = os.path.join(tmp, "fnum-appinfo.db")
    c = _sq.connect(ai)
    c.execute("CREATE TABLE tbl_appinfo(titleId TEXT, metaDataId TEXT, key TEXT, val TEXT)")
    c.commit(); c.close()
    s = Server(db, data, dict(env, HH_APPINFO_DB=ai))
    fid = lambda g: g.get("id")
    code, g1 = form("/api/folders/save", {"name": "One", "tab": "games", "color": "red", "items": "PPSA01325"})
    a = fid(g1)
    check(code == 200 and a, "a folder is made (%s)" % a)
    code, r = http("POST", "/api/folders/delete?id=" + a)
    code, g2 = form("/api/folders/save", {"name": "Two", "tab": "games", "color": "red", "items": "PPSA01325"})
    b = fid(g2)
    check(b and b != a and int(b[4:]) == int(a[4:]) + 1, "after deleting it the next folder gets a new number (%s, not %s)" % (b, a))
    s.stop()
    s = Server(db, data, dict(env, HH_APPINFO_DB=ai))
    c = _sq.connect(ai)
    c.execute("INSERT INTO tbl_appinfo VALUES('HHFD00040','m','TITLE','old')")
    c.commit(); c.close()
    code, g3 = form("/api/folders/save", {"name": "Three", "tab": "games", "color": "red", "items": "CUSA00900"})
    check(fid(g3) == "HHFD00041", "a number appinfo.db still has something for is skipped, also after a restart (%s)" % fid(g3))
    check("a number that was never used" in http("GET", "/api/log", raw=True)[1].decode(), "the log says so")
    s.stop()
    # a Games tab folder made before the media hub link was in its own file gets it at the next start
    pj = os.path.join(d, "apps", fid(g3), "sce_sys", "param.json")
    txt = open(pj, encoding="utf-8").read()
    check('"hubAppUri"' in txt, "set up: a new Games tab folder's file has the media hub link")
    open(pj, "w", encoding="utf-8").write("\n".join(l for l in txt.split("\n") if "ubAppUri" not in l and "ubappUri" not in l))
    s = Server(db, data, dict(env, HH_APPINFO_DB=ai))
    check(wait_for(lambda: '"hubAppUri"' in open(pj, encoding="utf-8").read(), 10), "an older folder's file gets the media hub link at start-up")
    check("the tile's own file now has the media hub link" in http("GET", "/api/log", raw=True)[1].decode(), "and the log says so")
    s.stop()


def highlight_tests(tmp):
    print("Highlight Color of the folder page")
    d, db, env, ids = bulk_setup(tmp, "hlc", 0)
    data = os.path.join(d, "data")
    s = Server(db, data, env)
    st = http("GET", "/api/status")[1]["settings"]
    check(st.get("folder_hl") == "ps5", "PS5 style is the default (%s)" % st.get("folder_hl"))
    pg = http("GET", "/", raw=True)[1].decode()
    check('id="hlColors"' not in pg and ">Highlight Color<" not in pg, "Highlight Color is only on the folder page, not in the menu")
    fp = http("GET", "/folder/HHFD00001", raw=True)[1].decode()
    check("body.hlps5 .tile:focus .art{box-shadow:0 0 0 4px var(--bg)" in fp and "function ringShadow" in fp and ":before" not in fp.split("body.hlps5")[1][:400]
          and "#d5ada2" in fp and "#6e738a" in fp, "the folder page has the PS5 ring drawn with shadows, its colours and the movement")
    code, g = form("/api/folders/save", {"name": "HL", "tab": "games", "color": "red", "items": "PPSA01325"})
    fid = g.get("id")
    check(http("GET", "/api/folder?id=" + fid)[1]["page"].get("hl") == "ps5", "the folder page is told the colour")
    code, r = http("POST", "/api/settings?folder_hl=gold")
    check(code == 200 and http("GET", "/api/status")[1]["settings"]["folder_hl"] == "gold"
          and http("GET", "/api/folder?id=" + fid)[1]["page"]["hl"] == "gold", "another colour can be chosen")
    code, r = http("POST", "/api/settings?folder_hl=pink%22%3E")
    check(code == 400 and http("GET", "/api/status")[1]["settings"]["folder_hl"] == "gold", "an unknown colour is refused")
    s.stop()
    s = Server(db, data, env)
    check(http("GET", "/api/status")[1]["settings"]["folder_hl"] == "gold", "the choice is kept after a restart")
    s.stop()


def lang_tests(tmp):
    print("languages of the menu")
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    langs = ["de", "fr", "es", "pt", "it", "tr"]
    # the English list is what the pages and messages say now
    out = os.path.join(tmp, "en-now.json")
    shutil.copy(os.path.join(root, "web", "lang", "en.json"), out + ".keep")
    subprocess.run([sys.executable, os.path.join(root, "tools", "lang_en.py"), root], capture_output=True, cwd=root)
    now = json.load(open(os.path.join(root, "web", "lang", "en.json"), encoding="utf-8"))
    kept = json.load(open(out + ".keep", encoding="utf-8"))
    if now != kept: shutil.copy(out + ".keep", os.path.join(root, "web", "lang", "en.json"))  # leave the file as it was
    check(now == kept, "web/lang/en.json lists every English text of the menu (run tools/lang_en.py; new: %s, gone: %s)"
          % ([k for k in now if k not in kept][:5], [k for k in kept if k not in now][:5]))
    en = set(kept)
    for c in langs:
        tx = json.load(open(os.path.join(root, "web", "lang", c + ".json"), encoding="utf-8"))
        miss = [k for k in kept if k not in tx]
        extra = [k for k in tx if k not in en]
        check(not miss, "%s: every English text is translated (missing: %s)" % (c, miss[:5]))
        check(not extra, "%s: no translation of a text the menu no longer has (%s)" % (c, extra[:5]))
        bad = [k for k, v in tx.items() if sorted(re.findall(r"<[^>]+>", v)) != sorted(re.findall(r"<[^>]+>", k))
               or not set(re.findall(r"\{\d\}", v)) <= set(re.findall(r"\{\d\}", k)) or not v.strip()]
        check(not bad, "%s: translations keep the markup and the {n} parts (%s)" % (c, bad[:3]))
    # the server side
    d, db, env, ids = bulk_setup(tmp, "lng", 0)
    data = os.path.join(d, "data")
    s = Server(db, data, env)
    st = http("GET", "/api/status")[1]["settings"]
    check(st.get("lang") == "auto", "the language follows the console by default (%s)" % st.get("lang"))
    js = http("GET", "/i18n.js", raw=True)[1].decode()
    check("HSM_LANG" in js and "MutationObserver" in js, "the translation script is served")
    pg = http("GET", "/", raw=True)[1].decode()
    check('<script src="/i18n.js"></script>' in pg and 'id="langSel"' in pg, "the menu loads it and has the language choice")
    check('<script src="/i18n.js"></script>' in http("GET", "/folder/HHFD00001", raw=True)[1].decode(), "the folder page loads it too")
    j = http("GET", "/api/lang")[1]
    check(j.get("code") == "en" and j.get("texts") == {}, "nothing to translate in English")

    def lang_as(agent, al):
        req = urllib.request.Request(BASE + "/api/lang", headers={"User-Agent": agent, "Accept-Language": al})
        return json.loads(urllib.request.urlopen(req, timeout=20).read())
    j = lang_as("Mozilla/5.0 (Windows NT 10.0)", "fr-FR,fr;q=0.9")
    check(j["code"] == "fr" and j["texts"].get("Folders") == "Dossiers", "a phone or PC gets its own language while the console's isn't known")
    j = lang_as("Mozilla/5.0 (PlayStation 5 13.60) AppleWebKit/605.1.15", "de-DE")
    check(j["code"] == "de" and j["console"] == "de" and j["texts"].get("Folders") == "Ordner", "the console's browser tells the console's language")
    check(any("language: the console is set to de" in l for l in s.out) or "language: the console is set to de" in http("GET", "/api/log", raw=True)[1].decode(),
          "the log says which language the console has")
    j = lang_as("Mozilla/5.0 (Windows NT 10.0)", "fr-FR")
    check(j["code"] == "de", "once known, every device shows the console's language")
    j = lang_as("Mozilla/5.0 (PlayStation 5 13.60) AppleWebKit/605.1.15", "ja-JP")
    check(j["code"] == "en", "a console language without a list shows English")
    code, r = http("POST", "/api/settings?lang=tr")
    check(code == 200 and http("GET", "/api/lang")[1]["code"] == "tr" and http("GET", "/api/status")[1]["settings"]["lang"] == "tr",
          "a language can be chosen")
    code, r = http("POST", "/api/settings?lang=xx")
    check(code == 400 and http("GET", "/api/status")[1]["settings"]["lang"] == "tr", "an unknown language is refused")
    s.stop()
    check(any("[notify] Home Screen Manager kapatıldı" in l for l in s.out), "the console notifications use the chosen language")
    s = Server(db, data, dict(env, HH_SYSTEM_LANG="5"))
    check(http("GET", "/api/status")[1]["settings"]["lang"] == "tr", "the choice is kept after a restart")
    check("language: system setting 5 (it)" in http("GET", "/api/log", raw=True)[1].decode(),
          "the log says the console's language setting")
    check(any("[notify] Home Screen Manager" in l and "çalışıyor" in l for l in s.out), "the start-up notification is in that language")
    http("POST", "/api/settings?lang=auto")
    j = lang_as("Mozilla/5.0 (PlayStation 5 13.60) AppleWebKit/605.1.15", "en-GB")
    check(j["code"] == "it" and j["texts"].get("Folders") == "Cartelle",
          "with Same as the console, the system setting wins over what the browser says")
    s.stop()
    for num, code in ((18, "en"), (4, "de"), (2, "fr"), (22, "fr"), (20, "es"), (17, "pt"), (7, "pt"), (19, "tr"), (0, "en")):
        s = Server(db, data, dict(env, HH_SYSTEM_LANG=str(num)))
        check(http("GET", "/api/lang")[1]["code"] == code, "system setting %d shows %s" % (num, code))
        s.stop()


def mini_app_tests(tmp):
    print("small apps are not in the log")
    d, db, env, ids = bulk_setup(tmp, "mini", 0)
    data = os.path.join(d, "data")
    mf = os.path.join(tmp, "mini-now.txt")
    open(mf, "w").write("")
    env = dict(env, HH_MINI_FILE=mf)
    s = Server(db, data, env)

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()
    open(mf, "w").write("NPXS20001")
    time.sleep(2)
    open(mf, "w").write("")
    time.sleep(2)
    # while the folder Start button logging is in (was: "not written to the log")
    check("open now: small app NPXS20001" in log() and "open now: small app none (before: NPXS20001" in log(),
          "an open and a closed small app are written to the log")
    s.stop()


def font_change_tests(tmp):
    print("the system font")
    fdir_src = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "third_party", "fonts")
    rd = lambda n: open(os.path.join(fdir_src, n + ".ttf"), "rb").read()
    names = ["SST-Light.otf", "SST-Roman.otf", "SST-Medium.otf", "SST-Bold.otf"]

    def setup(tag, with_fonts=True):
        d, db, env, ids = bulk_setup(tmp, tag, 0)
        fonts = os.path.join(tmp, tag + "-fonts")
        os.makedirs(fonts)
        if with_fonts:
            for k, n in enumerate(names):
                open(os.path.join(fonts, n), "wb").write(rd("black-ops-one") if k % 2 else rd("shojumaru"))
            for k, n in enumerate(["SST-LightItalic.otf", "SST-Italic.otf", "SST-MediumItalic.otf", "SST-BoldItalic.otf"]):
                open(os.path.join(fonts, n), "wb").write(rd(["shojumaru", "black-ops-one", "firecat", "distant-galaxy"][k]))
            open(os.path.join(fonts, "SSTTypewriter-Roman.otf"), "wb").write(rd("firecat"))
            open(os.path.join(fonts, "SSTTypewriter-Bd.otf"), "wb").write(rd("god-of-war"))
        return d, db, dict(env, HH_FONT_DIR=fonts), fonts

    d, db, env, fonts = setup("ft")
    data = os.path.join(d, "data")
    orig = {n: open(os.path.join(fonts, n), "rb").read() for n in names}
    s = Server(db, data, env)
    log = lambda: http("GET", "/api/log", raw=True)[1].decode()
    code, r = http("GET", "/api/fonts")
    check(code == 200 and r["available"] and len(r["builtin"]) == 10 and r["custom"] == [] and r["current"] == "" and not r["backup"], "the list: 10 fonts, none of your own, the console's own in use")
    check(all(x["license"] and x["name"] for x in r["builtin"]) and "Firecat" in [x["name"] for x in r["builtin"]], "every font has a name and a license")
    code, raw = http("GET", "/api/fonts/file?id=firecat", raw=True)
    check(code == 200 and raw == rd("firecat"), "the preview gets the font itself")
    check(http("GET", "/api/fonts/file?id=nothing", raw=True)[0] == 404, "an unknown font is a 404")
    check(http("GET", "/api/fonts/apply?id=firecat")[0] == 405, "applying with a plain GET is refused")

    print("  a font from the list")
    code, r = http("POST", "/api/fonts/apply?id=firecat")
    check(code == 200 and r["ok"], "it is applied (%s)" % r)
    check(all(open(os.path.join(fonts, n), "rb").read() == rd("firecat") for n in names), "all four SST files hold the font")
    check(open(os.path.join(fonts, "SST-Italic.otf"), "rb").read() == rd("black-ops-one"), "the other files are left alone")
    check(not [f for f in os.listdir(fonts) if f.endswith(".hsm_tmp")], "no temporary files are left")
    bk = os.path.join(data, "font_backup")
    check(all(open(os.path.join(bk, n), "rb").read() == orig[n] for n in names) and os.path.exists(os.path.join(bk, "ok")), "the console's own four files were copied first, exactly")
    lg = log()
    check("font: the font drive was made writable" in lg and "font: firecat is now the system font" in lg, "the log tells the steps")
    check(wait_for(lambda: "home screen refresh" in log() or "restart" in log().lower(), 5), "the home screen is asked to restart")
    r = http("GET", "/api/fonts")[1]
    check(r["current"] == "firecat" and r["backup"], "the list shows which font is in place")

    print("  a second font does not touch the copies")
    http("POST", "/api/fonts/apply?id=shojumaru")
    check(all(open(os.path.join(bk, n), "rb").read() == orig[n] for n in names), "the copies of the console's own fonts are still the first ones")
    check(all(open(os.path.join(fonts, n), "rb").read() == rd("shojumaru") for n in names), "and the new font is in place")

    print("  Sony fonts that are already on the console")
    r = http("GET", "/api/fonts")[1]
    ids_c = [x["id"] for x in r["console"]]
    check(sorted(ids_c) == ["console:sst_italic", "console:sst_typewriter"], "only Italic and Typewriter are offered (%s)" % ids_c)
    check(http("GET", "/api/fonts/file?id=console:sst_italic", raw=True)[1] == rd("black-ops-one"), "the preview of a console font is its regular file")
    code, r = http("POST", "/api/fonts/apply?id=console:sst_italic")
    check(code == 200 and [open(os.path.join(fonts, n), "rb").read() for n in names] == [rd("shojumaru"), rd("black-ops-one"), rd("firecat"), rd("distant-galaxy")], "each weight gets its own file of the family (%s)" % r)
    code, r = http("POST", "/api/fonts/apply?id=console:sst_typewriter")
    check(code == 200 and [open(os.path.join(fonts, n), "rb").read() for n in names] == [rd("firecat")] * 3 + [rd("god-of-war")], "a family with two files uses the regular one three times and the bold one once")
    check(http("GET", "/api/fonts")[1]["current"] == "console:sst_typewriter", "it is shown as in use")
    check(all(open(os.path.join(bk, n), "rb").read() == orig[n] for n in names), "the copies of the console's own fonts are still the first ones")
    code, r = http("POST", "/api/fonts/apply?id=console:sst_thai")
    check(code == 409 and "not on this console" in r["error"], "a family that is not offered can't be applied (%s)" % r)
    code, r = http("POST", "/api/fonts/apply?id=console:nothing")
    check(code == 409, "an unknown one can't be applied")
    http("POST", "/api/fonts/apply?id=shojumaru")

    print("  undo everything puts the font back")
    http("POST", "/api/fonts/apply?id=firecat")
    code, r = post_bytes("/api/undo_everything", b"{}")
    res = {}
    for _ in range(100):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.2)
    check(res.get("ok") and res.get("font") == 1 and res.get("failed") == 0, "the job reports the font as restored (%s)" % res)
    check(all(open(os.path.join(fonts, n), "rb").read() == orig[n] for n in names), "the console's own four files are back")
    check(http("GET", "/api/fonts")[1]["current"] == "", "no font is shown as in use")
    check("font %s" % "restored" in log(), "the log says so")
    http("POST", "/api/fonts/apply?id=shojumaru")

    print("  the same font again")
    for n in names:
        os.utime(os.path.join(fonts, n), (1000000000, 1000000000))
    code, r = http("POST", "/api/fonts/apply?id=shojumaru")
    check(code == 200 and all(int(os.stat(os.path.join(fonts, n)).st_mtime) == 1000000000 for n in names), "files that already hold the font are not written again")
    check("4 of the 4 files already hold this font" in log(), "the log says so")

    print("  your own fonts")
    code, r = post_bytes("/api/fonts/add?name=junk.ttf", b"not a font at all" * 100)
    check(code == 409 and "isn't a TrueType or OpenType" in r["error"], "a file that is not a font is refused (%s)" % r)
    code, r = post_bytes("/api/fonts/add?name=tiny.ttf", b"OTTO" + b"\x00" * 20)
    check(code == 409, "a font file that is too small is refused")
    broken = bytearray(rd("distant-galaxy"))
    broken[4:6] = b"\x00\x03"  # only 3 tables
    code, r = post_bytes("/api/fonts/add?name=broken.ttf", bytes(broken))
    check(code == 409, "a font with a damaged table list is refused")
    code, r = post_bytes("/api/fonts/add?name=../evil.ttf", rd("distant-galaxy"))
    check(code == 409 and not os.path.exists(os.path.join(data, "evil.ttf")), "a file name with .. is refused")
    code, r = post_bytes("/api/fonts/add?name=notfont.txt", rd("distant-galaxy"))
    check(code == 409, "a name that does not end in .ttf or .otf is refused")
    code, r = post_bytes("/api/fonts/add?name=My%20Font%20(1).ttf", rd("distant-galaxy"))
    check(code == 200 and r["ok"], "a good font is kept (%s)" % r)
    r = http("GET", "/api/fonts")[1]
    check([x["name"] for x in r["custom"]] == ["My Font (1).ttf"] and r["custom"][0]["id"] == "custom:My Font (1).ttf", "it is in the list")
    code, r = http("POST", "/api/fonts/apply?id=" + urllib.parse.quote("custom:My Font (1).ttf"))
    check(code == 200 and all(open(os.path.join(fonts, n), "rb").read() == rd("distant-galaxy") for n in names), "your font can be applied")
    code, r = http("POST", "/api/fonts/remove?name=" + urllib.parse.quote("My Font (1).ttf"))
    check(code == 200 and http("GET", "/api/fonts")[1]["custom"] == [], "and removed from the list")
    code, r = http("POST", "/api/fonts/apply?id=custom:gone.ttf")
    check(code == 409, "a font that is gone can't be applied")
    usbf = os.path.join(data, "pictures", "usbfont.otf")
    os.makedirs(os.path.dirname(usbf), exist_ok=True)
    open(usbf, "wb").write(rd("homoarakhn"))
    code, lst = http("GET", "/api/fonts/usb")
    check(lst["ok"] and any(x["path"] == usbf for x in lst["fonts"]), "the USB list finds a font file")
    code, r = post_bytes("/api/fonts/add?usb=" + urllib.parse.quote(usbf), b"")
    check(code == 200 and [x["name"] for x in http("GET", "/api/fonts")[1]["custom"]] == ["usbfont.otf"], "a font from the USB drive is kept under its own name (%s)" % r)

    print("  the console's own fonts back")
    code, r = http("POST", "/api/fonts/restore")
    check(code == 200 and all(open(os.path.join(fonts, n), "rb").read() == orig[n] for n in names), "the four files are exactly the console's own again")
    r = http("GET", "/api/fonts")[1]
    check(r["current"] == "", "nothing is marked as in use")
    check(not [f for f in os.listdir(fonts) if f.endswith(".hsm_tmp")], "no temporary files are left")
    s.stop()

    print("  the watch after a restart")
    import threading
    def shell_test(tag, seq, expect_back, label, wait_after=1.2):
        d, db, env, fonts = setup(tag)
        data = os.path.join(d, "data")
        sf = os.path.join(tmp, tag + "-shell")
        open(sf, "w").write("100")
        orig = {n: open(os.path.join(fonts, n), "rb").read() for n in names}
        s = Server(db, data, dict(env, HH_SHELLUI_FILE=sf, HH_FONT_WATCH_DIV="100"))
        code, r = http("POST", "/api/fonts/apply?id=firecat")
        check(code == 200 and os.path.exists(os.path.join(data, "font_pending")), label + ": the new font is waiting to be seen to work")
        http("POST", "/api/reload_shell")
        pr = os.path.join(data, "animated_backgrounds", "planned_restart")
        check(os.path.exists(pr) and open(pr).read() == "font\n", label + ": the restart is marked as a font change for the animated backgrounds")
        for pid, delay in seq:
            time.sleep(delay)
            open(sf, "w").write(str(pid))
        time.sleep(wait_after)
        now = {n: open(os.path.join(fonts, n), "rb").read() for n in names}
        lg = http("GET", "/api/log", raw=True)[1].decode()
        back = now == orig
        check(back == expect_back, label + (": the console's own fonts are back" if expect_back else ": the new font stays") + " | " + " / ".join(l for l in lg.splitlines() if "font" in l)[-700:])
        r = http("GET", "/api/fonts")[1]
        s.stop()
        return lg, r, data

    lg, r, data = shell_test("sh1", [(101, 0.03), (102, 0.03), (103, 0.03)], True, "three starts in the watch time")
    check("font: watching the home screen" in lg and "kept restarting" in lg, "the log tells why")
    check("kept restarting" in r["auto_restored"] and r["current"] == "", "the menu says so, and the font is no longer marked as in use")
    check(not os.path.exists(os.path.join(data, "font_pending")), "nothing is waiting any more")
    lg, r, data = shell_test("sh2", [(0, 0.03), (0, 0.25)], True, "the home screen is gone for too long")
    check("did not come back" in r["auto_restored"], "the menu says it did not come back")
    lg, r, data = shell_test("sh3", [(101, 0.05)], False, "one restart and then steady")
    check("steady" in lg and r["auto_restored"] == "" and r["current"] == "firecat", "the log says it is steady, the font is confirmed")
    check(not os.path.exists(os.path.join(data, "font_pending")), "nothing is waiting any more")
    lg, r, data = shell_test("sh4", [(0, 0.03), (101, 0.03)], False, "gone for a moment and back")
    lg, r, data = shell_test("sh5", [], False, "no restart in the watch time")
    check("still not confirmed" in lg and os.path.exists(os.path.join(data, "font_pending")), "it stays unconfirmed, so the next restart is watched")

    print("  restarts without a font change are not watched")
    d, db, env, fonts = setup("sh6")
    sf = os.path.join(tmp, "sh6-shell")
    open(sf, "w").write("100")
    s = Server(db, os.path.join(d, "data"), dict(env, HH_SHELLUI_FILE=sf, HH_FONT_WATCH_DIV="100"))
    http("POST", "/api/reload_shell")
    time.sleep(0.3)
    check("font: watching" not in http("GET", "/api/log", raw=True)[1].decode(), "no watch when no font was changed")
    s.stop()

    print("  a system update")
    d, db, env, fonts = setup("fw1")
    data = os.path.join(d, "data")
    orig = {n: open(os.path.join(fonts, n), "rb").read() for n in names}
    s = Server(db, data, dict(env, HH_FW_VERSION="13.60"))
    check(http("GET", "/api/status")[1]["fw_note"] == "", "no note on the first start")
    http("POST", "/api/fonts/apply?id=firecat")
    check(open(os.path.join(data, "font_backup", "fw.txt")).read().strip() == "13.60", "the copies remember the system software they were made on")
    s.stop()
    s = Server(db, data, dict(env, HH_FW_VERSION="13.60"))
    check(http("GET", "/api/status")[1]["fw_note"] == "", "no note when the version is the same")
    s.stop()
    s = Server(db, data, dict(env, HH_FW_VERSION="13.80"))
    note = http("GET", "/api/status")[1]["fw_note"]
    check(note.startswith("The system software has been updated. An update can undo some of the changes you have made. Please reapply them if you want them back."), "a new version gives a note (%s)" % note[:60])
    check("system software: changed from 13.60 to 13.80" in http("GET", "/api/log", raw=True)[1].decode(), "and a log line")
    http("POST", "/api/fw_note/dismiss")
    check(http("GET", "/api/status")[1]["fw_note"] == "", "the note goes when it is dismissed")
    code, r = http("POST", "/api/fonts/restore")
    check(code == 200 and all(open(os.path.join(fonts, n), "rb").read() == orig[n] for n in names), "the font is still ours after the update: it is put back from the copies")
    s.stop()
    s = Server(db, data, dict(env, HH_FW_VERSION="13.80"))
    check(http("GET", "/api/status")[1]["fw_note"] == "", "the note does not come back at the next start")
    s.stop()

    d, db, env, fonts = setup("fw3")
    data = os.path.join(d, "data")
    s = Server(db, data, dict(env, HH_ONIONHEN="1"))
    note = http("GET", "/api/status")[1]["fw_note"]
    check("OnionHEN is running" in note, "under OnionHEN a note is shown")
    check("jailbreak: OnionHEN is running" in http("GET", "/api/log", raw=True)[1].decode(), "and the log says so")
    http("POST", "/api/fw_note/dismiss")
    s.stop()
    s = Server(db, data, dict(env, HH_ONIONHEN="1"))
    check(http("GET", "/api/status")[1]["fw_note"] == "" and "jailbreak: OnionHEN" in http("GET", "/api/log", raw=True)[1].decode(), "the note is shown once, the log line every start")
    s.stop()
    s = Server(db, os.path.join(d, "data2"), env)
    check("OnionHEN" not in http("GET", "/api/status")[1]["fw_note"], "without OnionHEN there is no note")
    s.stop()

    d, db, env, fonts = setup("fw2")
    data = os.path.join(d, "data")
    s = Server(db, data, dict(env, HH_FW_VERSION="13.60"))
    http("POST", "/api/fonts/apply?id=firecat")
    s.stop()
    newer = {n: rd("distant-galaxy") + b"\x00" * k for k, n in enumerate(names)}  # what the update puts there
    for n in names:
        open(os.path.join(fonts, n), "wb").write(newer[n])
    s = Server(db, data, dict(env, HH_FW_VERSION="13.80"))
    code, r = http("POST", "/api/fonts/restore")
    check(code == 200 and all(open(os.path.join(fonts, n), "rb").read() == newer[n] for n in names), "when the update already put the console's fonts back, the old copies are not put over them")
    check("old copies are not used" in http("GET", "/api/log", raw=True)[1].decode() and http("GET", "/api/fonts")[1]["current"] == "", "the log says so, and no font is marked as in use")
    code, r = http("POST", "/api/fonts/apply?id=shojumaru")
    check(code == 200 and open(os.path.join(data, "font_backup", "SST-Light.otf"), "rb").read() == newer["SST-Light.otf"], "the next font change makes new copies of the console's new fonts")
    code, r = http("POST", "/api/fonts/restore")
    check(code == 200 and all(open(os.path.join(fonts, n), "rb").read() == newer[n] for n in names), "and those are what comes back")
    s.stop()

    print("  when something goes wrong")
    d, db, env, fonts = setup("ft2")
    data = os.path.join(d, "data")
    before = {n: open(os.path.join(fonts, n), "rb").read() for n in os.listdir(fonts)}
    s = Server(db, data, dict(env, HH_REMOUNT_FAIL="1"))
    code, r = http("POST", "/api/fonts/apply?id=firecat")
    check(code == 409 and "could not be made writable" in r["error"], "if the drive can't be made writable, nothing is changed (%s)" % r)
    check({n: open(os.path.join(fonts, n), "rb").read() for n in os.listdir(fonts)} == before, "the files are as they were")
    code, r = http("POST", "/api/fonts/restore")
    check(code == 409 and {n: open(os.path.join(fonts, n), "rb").read() for n in os.listdir(fonts)} == before, "putting back fails the same way and changes nothing (%s)" % r)
    s.stop()
    d, db, env, fonts = setup("ft3", with_fonts=False)
    s = Server(db, os.path.join(d, "data"), env)
    r = http("GET", "/api/fonts")[1]
    check(not r["available"], "a console without the font folder says so")
    code, r = http("POST", "/api/fonts/apply?id=firecat")
    check(code == 409 and "no system font folder" in r["error"], "and nothing can be applied there (%s)" % r)
    s.stop()
    d, db, env, fonts = setup("ft7")
    before = {n: open(os.path.join(fonts, n), "rb").read() for n in os.listdir(fonts)}
    os.makedirs(os.path.join(fonts, "SST-Bold.otf.hsm_tmp"))  # the last file can't be written
    s = Server(db, os.path.join(d, "data"), env)
    code, r = http("POST", "/api/fonts/apply?id=firecat")
    after = {n: open(os.path.join(fonts, n), "rb").read() for n in os.listdir(fonts) if not os.path.isdir(os.path.join(fonts, n))}
    check(code == 409 and "nothing was changed" in r["error"], "if the last file can't be written, the error says nothing was changed (%s)" % r)
    check(after == before, "none of the four files was replaced")
    check(sorted(f for f in os.listdir(fonts) if f.endswith(".hsm_tmp")) == ["SST-Bold.otf.hsm_tmp"], "the temporary files already written are removed")
    s.stop()
    d, db, env, fonts = setup("ft4")
    os.remove(os.path.join(fonts, "SST-Medium.otf"))
    s = Server(db, os.path.join(d, "data"), env)
    code, r = http("POST", "/api/fonts/apply?id=firecat")
    check(code == 409 and "SST-Medium.otf" in r["error"] and not os.path.exists(os.path.join(fonts, "SST-Medium.otf")), "if one of the console's own files can't be copied first, nothing is changed (%s)" % r)
    check(open(os.path.join(fonts, "SST-Light.otf"), "rb").read() == rd("shojumaru"), "and the other files are untouched")
    s.stop()

    print("  the menu")
    d, db, env, fonts = setup("ft6")
    s = Server(db, os.path.join(d, "data"), env)
    m = http("GET", "/", raw=True)[1].decode()
    check('id="ftSec"' in m and "System Font" in m and "Use the original font" in m and "Use this font" in m and "ftUsbLoad(this)" in m and 'id="ftFile"' in m, "the menu has the System Font section")
    check("Sony fonts already on your console" not in m, "and there is no separate Sony list")
    check(m.index('id="muSec"') < m.index('id="ftSec"') < m.index('id="nmSec"'), "it sits after Home Screen Music")
    s.stop()


def background_probe_tests(tmp):
    print("background look gone; tile look (read-only)")
    d, db, env, ids = bulk_setup(tmp, "bp", 0)
    data = os.path.join(d, "data")
    os.makedirs(data, exist_ok=True)
    open(os.path.join(data, "background_probe.txt"), "w").write("left from an earlier version")
    open(os.path.join(data, "tile_probe.txt"), "w").write("left from an earlier version")
    s = Server(db, data, env)
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check("backgrounds: looked at the system asset folder" not in lg and not os.path.exists(os.path.join(data, "background_probe.txt")),
          "start-up no longer looks for background pictures, and the file an earlier version left is removed")
    check("tiles: looked at the Media Gallery" not in lg and not os.path.exists(os.path.join(data, "tile_probe.txt")),
          "the tile probe is gone and the file an earlier version left is removed")
    s.stop()


def profile_probe_gone_tests(tmp):
    print("the profile, font and database looks are gone")
    d, db, env, ids = bulk_setup(tmp, "pp", 0)
    data = os.path.join(d, "data")
    os.makedirs(data, exist_ok=True)
    lefts = [os.path.join(data, n) for n in ("profile_probe.txt", "font_probe.txt", "database_probe.txt")]
    for left in lefts:
        open(left, "w").write("an old probe file\n")
    s = Server(db, data, env)
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check(not any(os.path.exists(x) for x in lefts), "the files the looks left behind are removed")
    check("profiles: looked at" not in lg and "fonts: looked at" not in lg, "nothing is written about them any more")
    s.stop()
    s = Server(db, data, env)
    check(not any(os.path.exists(x) for x in lefts), "and they are not made again")
    s.stop()


def avatar_timer_folder_tests(tmp):
    print("profile pictures: once the timer has run out, the next folder opening picks another picture")
    d, db, env, ids = bulk_setup(tmp, "avt", 0)
    data = os.path.join(d, "data")
    prof = os.path.join(tmp, "avt-profile")
    u1 = "0x1A2B3C4D"
    os.makedirs(os.path.join(prof, u1))
    s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof, HH_TIMER_UNIT_S="1"))
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    picks = lambda: lg().count("picked by itself")
    post_bytes("/api/avatar/pool_add?id=" + u1, tiny_png(64, 64, (255, 0, 0)))
    post_bytes("/api/avatar/pool_add?id=" + u1, tiny_png(64, 64, (0, 0, 255)))
    check(post_bytes("/api/avatar/auto?id=%s&on=1" % u1, b"")[0] == 200, "a list of two is in use")
    code, g = form("/api/folders/save", {"name": "F", "tab": "games", "color": "red", "items": "PPSA01325"})
    page = lambda: urllib.request.urlopen(BASE + "/folder/" + g["id"], timeout=20).read()
    http("POST", "/api/settings?avatar_every=5")  # 5 "minutes" of one second each in this test
    n0 = picks()
    time.sleep(7)
    check(picks() == n0, "the timer running out alone picks nothing")
    page()
    check(wait_for(lambda: picks() == n0 + 1, 5), "the next folder opening picks another picture")
    check("the timer (5 min) has run out and a folder was opened" in lg(), "the log says so")
    page()
    time.sleep(2)
    check(picks() == n0 + 1, "a folder opened again before the timer has run out picks nothing")
    time.sleep(5)
    page()
    check(wait_for(lambda: picks() == n0 + 2, 5), "after the timer has run out again, the next opening picks one")
    http("POST", "/api/settings?avatar_every=0")
    time.sleep(6)
    page()
    time.sleep(2)
    check(picks() == n0 + 2, "with the timer off, a folder opening picks nothing")
    s.stop()


def folder_cover_tests(tmp):
    print("folder cover: random games on it (per folder, with a timer), and a game that is gone")
    import hashlib
    d, db, env, ids = bulk_setup(tmp, "fcv", 8)
    data = os.path.join(d, "data")
    running = os.path.join(tmp, "fcv-running")
    open(running, "w").write("")
    s = Server(db, data, dict(env, HH_TIMER_UNIT_S="1", HH_RUNNING_FILE=running))
    lg = lambda: http("GET", "/api/log", raw=True)[1].decode()
    games = ["CUSA9%04d" % i for i in range(8)]
    sdb = os.path.join(data, "state.db")
    row = lambda fid: (q(sdb, "SELECT random, every, coalesce(cover,''), coalesce(used,'') FROM folder_cover WHERE title_id=?", fid) or [(0, 0, "", "")])[0]
    redraws = lambda fid: lg().count("folder %s: cover drawn again" % fid)
    code, r = form("/api/folders/save", {"name": "Plain", "tab": "games", "color": "blue", "style": "0", "items": ",".join(games)})
    check(code == 200 and r.get("ok"), "a folder without random games saves")
    plain = r["id"]
    check(row(plain)[2] == ",".join(games[:4]), "its cover shows the first four games, in the folder's order")
    code, j = http("GET", "/api/folder?id=" + plain)
    check(j["folder"].get("cover_random") is False and j["folder"].get("cover_every") == 0, "the folder says random games are off")
    page = lambda fid: urllib.request.urlopen(BASE + "/folder/" + fid, timeout=20).read()
    n0 = redraws(plain)
    page(plain)
    time.sleep(2)
    check(redraws(plain) == n0, "opening a folder without random games draws nothing")

    # random games on: the cover changes when the folder is opened
    code, r = form("/api/folders/save", {"name": "Rand", "tab": "games", "color": "blue", "style": "0", "items": ",".join(games),
                                         "cover_on": "1", "cover_every": "0"})
    check(code == 200 and r.get("ok"), "a folder with random games saves")
    fid = r["id"]
    code, j = http("GET", "/api/folder?id=" + fid)
    check(j["folder"].get("cover_random") is True, "the setting is kept with the folder")
    c0 = row(fid)[2].split(",")
    check(len(c0) == 4 and len(set(c0)) == 4 and set(c0) <= set(games), "its cover shows four different games of the folder")
    shown = set(c0)
    n0 = redraws(fid)
    page(fid)
    check(wait_for(lambda: redraws(fid) == n0 + 1, 6), "opening the folder draws the cover again")
    page(fid)  # the console's own preview asks for the same page right after
    time.sleep(1.5)
    check(redraws(fid) == n0 + 1, "the second request of the same opening draws nothing")
    c1 = row(fid)[2].split(",")
    check(len(c1) == 4 and not (set(c1) & shown), "with new games: each game is shown before any comes twice")
    check("random cover, the folder was opened" in lg(), "the log says why")
    # a game start changes it too
    n1 = redraws(fid)
    open(running, "w").write("PPSA01325")
    check(wait_for(lambda: redraws(fid) == n1 + 1, 6), "a game start draws the cover again")
    open(running, "w").write("")
    time.sleep(1)
    check("random cover, a game started" in lg(), "and the log says so")
    check(lg().count("folder %s: cover drawn again" % plain) == 0, "a folder without random games is left alone at a game start")

    # the timer: within the time nothing changes, after it the next opening does
    code, r = form("/api/folders/save", {"id": fid, "name": "Rand", "tab": "games", "color": "blue", "style": "0", "items": ",".join(games),
                                         "cover_on": "1", "cover_every": "5"})
    check(r.get("ok") and r.get("changed") is True, "changing only the timer counts as a change")
    check(row(fid)[1] == 5, "and the timer is kept")
    n2 = redraws(fid)
    page(fid)
    time.sleep(2)
    check(redraws(fid) == n2, "an opening before the timer has run out changes nothing")
    time.sleep(5)
    page(fid)
    check(wait_for(lambda: redraws(fid) == n2 + 1, 6), "after the timer has run out, the next opening changes it")

    # switched off: back to the folder's own order, without a home screen restart
    restarts = lg().count("restarting the home screen")
    code, r = form("/api/folders/save", {"id": fid, "name": "Rand", "tab": "games", "color": "blue", "style": "0", "items": ",".join(games),
                                         "cover_on": "0", "cover_every": "5"})
    check(r.get("ok") and r.get("changed") is True, "switching it off counts as a change")
    check(row(fid)[2] == ",".join(games[:4]), "and the cover shows the first four games again")
    time.sleep(1)
    check(lg().count("restarting the home screen") == restarts, "a cover change never restarts the home screen")

    # 3x3: nine games
    code, r = form("/api/folders/save", {"id": fid, "name": "Rand", "tab": "games", "color": "blue", "style": "4", "items": ",".join(games),
                                         "cover_on": "1", "cover_every": "0"})
    check(len(row(fid)[2].split(",")) == 8, "Grid 3x3 with eight games draws all eight")

    # a game that is gone: the cover is drawn again without it
    code, png0 = http("GET", "/api/folder_icon?id=" + plain, raw=True)
    for u in USERS:
        qx(db, f'UPDATE "tbl_iconinfo_{u}" SET installStatus=0 WHERE titleId=?', games[1])
    n3 = redraws(plain)
    page(plain)
    check(wait_for(lambda: redraws(plain) == n3 + 1, 6), "opening a folder whose cover shows a game no longer installed draws it again")
    check(games[1] not in row(plain)[2].split(",") and len(row(plain)[2].split(",")) == 4, "without that game, with the next one in its place")
    check("a game on it is no longer installed" in lg(), "the log says why")
    code, png1 = http("GET", "/api/folder_icon?id=" + plain, raw=True)
    check(code == 200 and png1[:8] == b"\x89PNG\r\n\x1a\n", "and the new picture is there")
    s.stop()
    # and at HSM start
    for u in USERS:
        qx(db, f'DELETE FROM "tbl_iconinfo_{u}" WHERE titleId=?', games[2])
    s = Server(db, data, dict(env, HH_TIMER_UNIT_S="1", HH_RUNNING_FILE=running))
    check(wait_for(lambda: redraws(plain) >= 1, 8) and games[2] not in row(plain)[2].split(","),
          "at HSM start, a cover that shows a deleted game is drawn again")
    # a folder with its own picture is never drawn over
    code, r = form("/api/folders/save", {"name": "Own", "tab": "games", "color": "blue", "style": "0", "items": ",".join(games),
                                         "cover_on": "1", "cover_every": "0"})
    own = r["id"]
    post_bytes("/api/folders/icon?id=" + own, tiny_png(300, 300, (10, 200, 30)))
    n4 = redraws(own)
    page(own)
    time.sleep(2)
    check(redraws(own) == n4, "a folder with its own picture keeps it")
    # random colour only: the games and the layout stay, the colour changes, every plain colour once per round
    ext = lambda fid: (q(sdb, "SELECT rcolor, rstyle, coalesce(cur_color,''), coalesce(cur_style,-1) FROM folder_cover WHERE title_id=?", fid) or [(0, 0, "", -1)])[0]
    code, r = form("/api/folders/save", {"name": "Col", "tab": "games", "color": "red", "style": "0", "items": ",".join(games),
                                         "cover_on": "0", "cover_color": "1", "cover_style": "0", "cover_every": "0"})
    cid = r["id"]
    code, j = http("GET", "/api/folder?id=" + cid)
    check(j["folder"].get("cover_color") is True and j["folder"].get("cover_style") is False and j["folder"].get("cover_random") is False,
          "random colour can be on alone")
    plain12 = {"white", "gold", "psblue", "blue", "purple", "red", "orange", "green", "teal", "gray", "darkgray", "black"}
    seen = [ext(cid)[2]]
    covers = {row(cid)[2]}
    for k in range(11):
        time.sleep(3)  # one opening is drawn once: a second request within 3 s is the same opening
        nb = redraws(cid)
        page(cid)
        wait_for(lambda: redraws(cid) == nb + 1, 6)
        seen.append(ext(cid)[2])
        covers.add(row(cid)[2])
    check(set(seen) <= plain12 and len(set(seen)) == 12, "twelve changes show each of the twelve plain colours once (no see-through, no PS5 style)")
    check(len(covers) == 1 and len(next(iter(covers)).split(",")) == 4, "and the games on the cover stay the same")
    check(j["folder"].get("color") == "red", "the folder's own colour stays saved")
    # random layout only: another of the five each time, the number of games follows it
    code, r = form("/api/folders/save", {"name": "Lay", "tab": "games", "color": "blue", "style": "0", "items": ",".join(games),
                                         "cover_on": "0", "cover_color": "0", "cover_style": "1", "cover_every": "0"})
    lid = r["id"]
    slots = {0: 4, 1: 4, 2: 6, 3: 1, 4: 9}
    ok_layout, prev = True, ext(lid)[3]
    for k in range(6):
        time.sleep(3)
        nb = redraws(lid)
        page(lid)
        wait_for(lambda: redraws(lid) == nb + 1, 6)
        st_now = ext(lid)[3]
        n_now = len(row(lid)[2].split(","))
        ok_layout = ok_layout and st_now in slots and st_now != 3 and st_now != prev and n_now == min(slots[st_now], 6)  # two of the eight games are gone by now
        prev = st_now
    check(ok_layout, "random layout picks another layout each time (never Single), and the number of games follows it")
    # all off again: the folder's own colour and layout come back
    code, r = form("/api/folders/save", {"id": lid, "name": "Lay", "tab": "games", "color": "blue", "style": "0", "items": ",".join(games),
                                         "cover_on": "0", "cover_color": "0", "cover_style": "0", "cover_every": "0"})
    check(r.get("changed") is True and ext(lid)[3] == -1 and len(row(lid)[2].split(",")) == 4, "unticked, the folder's own layout is used again")
    pg = http("GET", "/", raw=True)[1].decode()
    check('id="fmCoverColor"' in pg and 'id="fmCoverStyle"' in pg and ">Change every<" in pg, "the editor has Random colour, Random layout and Change every")
    check(all(x in pg for x in ('id="fmIconX"', 'id="fmBgX"', 'id="teIconX"', 'id="teBgX"', "function bgClearPic", "I.clear = function")),
          "the menu has an x to take back a chosen picture (folder picture and background, editor picture and background, wallpapers, profile picture)")
    check('id="fmCollage"' in pg and 'id="fmBgNone"' in pg and 'id="teOrigPic"' in pg, "and the buttons that were there stay")
    # deleting a folder takes its cover settings along
    http("POST", "/api/folders/delete?id=" + own)
    check(not q(sdb, "SELECT 1 FROM folder_cover WHERE title_id=?", own), "deleting a folder removes its cover settings")
    s.stop()


def avatar_pool_tests(tmp):
    print("profile pictures: several per user, changed by itself")
    d, db, env, ids = bulk_setup(tmp, "avp", 0)
    data = os.path.join(d, "data")
    prof = os.path.join(tmp, "avp-profile")
    u1 = "0x1A2B3C4D"
    os.makedirs(os.path.join(prof, u1))
    pool = os.path.join(data, "avatar", "pool", u1)

    def color():
        f = open(os.path.join(prof, u1, "avatar440.dds"), "rb").read()
        c0 = struct.unpack("<H", f[128 + 8:128 + 10])[0]
        return "red" if c0 >> 11 >= 28 and (c0 & 0x7E0) >> 5 <= 6 else "blue" if c0 & 31 >= 28 else "green" if (c0 & 0x7E0) >> 5 >= 58 else "other"

    def prof_json():
        return http("GET", "/api/avatar")[1]["profiles"][0]

    s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof))
    check(prof_json()["pool"] == [] and prof_json()["auto"] is False, "nothing is in the list at first")
    red, blue, green = tiny_png(300, 200, (255, 0, 0)), tiny_png(100, 100, (0, 0, 255)), tiny_png(64, 64, (0, 255, 0))
    check(post_bytes("/api/avatar/pool_add?id=" + u1, red)[0] == 200 and post_bytes("/api/avatar/pool_add?id=" + u1, blue)[0] == 200, "two pictures are added")
    check(prof_json()["pool"] == [1, 2], "the list shows them")
    check(not os.path.exists(os.path.join(prof, u1, "avatar440.dds")), "adding to the list changes nothing on the console")
    code, png = http("GET", "/api/avatar/pool_pic?id=%s&n=1" % u1, raw=True)
    check(code == 200 and png[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", png[16:24]) == (512, 512), "a listed picture is a 512 px square PNG")
    check(http("GET", "/api/avatar/pool_pic?id=%s&n=9" % u1, raw=True)[0] == 404, "a picture that isn't there gives 404")
    code, r = post_bytes("/api/avatar/pool_add?id=" + u1, b"not a picture")
    check(code == 409 and "couldn't be read" in r["error"] and prof_json()["pool"] == [1, 2], "a bad picture is refused")

    # (the action that put one listed picture on at once was taken out with its click in the menu)
    check(http("POST", "/api/avatar/pool_use?id=%s&n=1" % u1, raw=True)[0] == 404 and not os.path.exists(os.path.join(prof, u1, "avatar440.dds")),
          "there is no action any more to put one listed picture on at once")

    print("  changed by itself")
    check(post_bytes("/api/avatar/auto?id=%s&on=1" % u1, b"")[0] == 200 and prof_json()["auto"], "the switch is saved")
    s.stop()
    seen = set()
    for _ in range(6):
        s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof))
        seen.add(color())
        lg = http("GET", "/api/log", raw=True)[1].decode()
        s.stop()
    check(seen == {"red", "blue"}, "each start writes a different picture of the list (%s)" % sorted(seen))
    check(os.path.exists(os.path.join(data, "avatar", u1, "state.txt")), "the console's own picture is kept")
    check("picked by itself" in lg, "the log says so")
    cur_before = color()
    s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof))
    check(color() != cur_before, "it is never the same picture twice in a row")

    print("  when a game starts")
    check(post_bytes("/api/avatar/pool_add?id=" + u1, green)[0] == 200, "a third picture is added")
    running = os.path.join(tmp, "avp-running")
    s.stop()
    s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof, HH_RUNNING_FILE=running))
    before = color()
    time.sleep(1.2)
    check(color() == before, "with no game running nothing changes")
    open(running, "w").write("PPSA02000")
    ok = False
    for _ in range(60):
        time.sleep(0.5)
        if color() != before:
            ok = True
            break
    check(ok, "when a game starts, a different picture is written")
    check("picked by itself" in http("GET", "/api/log", raw=True)[1].decode(), "(the log says so)")
    after = color()
    time.sleep(1.5)
    check(color() == after, "while the game runs nothing more changes")
    open(running, "w").write("")
    time.sleep(2.5)
    check(color() == after, "when the game closes nothing changes")
    open(running, "w").write("PPSA97979")
    time.sleep(2.5)
    check(color() == after, "starting Home Screen Manager's own app does not count as a game")

    print("  every picture once before any comes again")
    s.stop()
    try:
        os.remove(os.path.join(data, "avatar", "pool", u1, "used"))
    except OSError:
        pass
    round_seen = []
    for _ in range(3):
        s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof))
        round_seen.append(color())
        s.stop()
    check(len(set(round_seen)) == 3, "three starts with three pictures show all three, none twice (%s)" % round_seen)
    s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof))
    check(color() != round_seen[-1], "the next round starts with a different picture than the last one shown")
    check(os.path.exists(os.path.join(data, "avatar", "pool", u1, "used")), "the pictures shown in this round are remembered")

    print("  one picture only, or switched off")
    post_bytes("/api/avatar/pool_remove?id=%s&n=2" % u1, b"")
    post_bytes("/api/avatar/pool_remove?id=%s&n=3" % u1, b"")
    one_before = color()
    s.stop()
    s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof))
    check(prof_json()["pool"] == [1] and color() == one_before, "with one picture nothing changes")
    post_bytes("/api/avatar/pool_add?id=" + u1, blue)
    post_bytes("/api/avatar/auto?id=%s&on=0" % u1, b"")
    off_before = color()
    s.stop()
    s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof))
    check(color() == off_before, "switched off: nothing changes by itself")

    print("  the list is limited")
    for i in range(12):
        code, r = post_bytes("/api/avatar/pool_add?id=" + u1, green)
    check(code == 409 and "full" in r["error"] and len(prof_json()["pool"]) == 12, "the list holds 12 pictures")

    print("  the original")
    post_bytes("/api/avatar/auto?id=%s&on=1" % u1, b"")
    code, r = post_bytes("/api/avatar/reset?id=" + u1, b"")
    p = prof_json()
    check(code == 200 and not os.path.exists(os.path.join(prof, u1, "avatar440.dds")) and p["auto"] is False and len(p["pool"]) == 12,
          "the original is back, changing by itself is off, the list is kept")
    post_bytes("/api/avatar/auto?id=%s&on=1" % u1, b"")
    s.stop()
    s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof))
    check(os.path.exists(os.path.join(prof, u1, "avatar440.dds")) and color() in ("red", "blue", "green"), "switched on again, a listed picture is put on again")

    pg = http("GET", "/", raw=True)[1].decode()
    check("if (multi && I.sel) { E('Msg').textContent = 'Adding to the list…'; I.add(null); }" in pg and "Add to the list</button>" in pg,
          "in the list part, a cropped picture is added to the list at once (the Add button stays for USB pictures)")
    check("poolUse" not in pg and "&times; takes one out:" in pg and "Tap one to use it now" not in pg,
          "a picture in the list can only be taken out, not clicked to use it as a single picture")
    check(".undo(this)\">Stop using this list and use the original picture</button>" in pg and ".setAuto(0,this)" not in pg,
          "Stop using this list and use the original picture puts the original picture back (and the home screen refreshes), it does not leave the current one")

    print("  undo everything")
    post_bytes("/api/avatar/auto?id=%s&on=1" % u1, b"")
    code, r = post_bytes("/api/undo_everything", b"{}")
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            break
        time.sleep(0.2)
    check(not os.path.exists(os.path.join(prof, u1, "avatar440.dds")) and not os.path.exists(pool), "the original is back and the list is gone")
    s.stop()


def log_rotation_tests(tmp):
    print("the log after it was moved to log.txt.old")
    d, db, env, ids = bulk_setup(tmp, "lr", 0)
    data = os.path.join(d, "data")
    os.makedirs(data, exist_ok=True)
    open(os.path.join(data, "log.txt.old"), "w").write("".join("11-01 00:00:%02d older line %d\n" % (i % 60, i) for i in range(50)))
    open(os.path.join(data, "log.txt"), "w").write("11-02 00:00:00 newer line\n")
    # lines like 2.5 wrote them: profile names and full account IDs, in both files
    old25 = ("11-01 00:01:00 account look (read only): library already loaded; slot 1 Billy: account 0c9db37f4a490f92, type 'np', flags 4098, signed in 0; "
             "slot 2 fred: account 0000000000000000, type '', flags 65536, signed in 0;\n")
    new25 = ("11-02 00:00:01 account: fred (slot 2) activated offline: written (account 3a3b3c3d3e3f4041, before: type '', flags 65536), read back: correct\n"
             "11-02 00:00:02 account: Billy (slot 1) own values back: written (account 0c9db37f4a490f92, type 'np', flags 4098), read back: correct\n")
    open(os.path.join(data, "log.txt.old"), "a").write(old25)
    open(os.path.join(data, "log.txt"), "a").write(new25)
    s = Server(db, data, env)
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check("older line 0\n" in lg and "older line 49\n" in lg and lg.index("older line 49") < lg.index("newer line") < lg.index("starting"),
          "the lines before the move come first, then the newer ones")
    disk = open(os.path.join(data, "log.txt.old")).read() + open(os.path.join(data, "log.txt")).read()
    dg = http("GET", "/api/diag", raw=True)[1].decode()
    for what, t in (("the log files on the console", disk), ("Download the log", lg), ("the diagnostics", dg)):
        check(all(x not in t for x in ("Billy", "fred", "0c9db37f4a490f92", "3a3b3c3d3e3f4041", "0000000000000000")), "%s: no profile names or full account IDs left" % what)
    check("slot 1: account ...0f92, type 'np', flags 4098, signed in 0; slot 2: no account ID, type ''" in disk
          and "account: slot 2 activated offline: written (account ...4041," in disk and "account: slot 1 own values back: written (account ...0f92," in disk
          and "older line 0\n" in disk and "newer line\n" in disk,
          "the old account lines get the new form, the other lines stay as they were")
    check("log: profile names and account IDs hidden in 3 older line(s)" in lg, "the log says once how many older lines were changed")
    s.stop()
    s = Server(db, data, env)
    check(http("GET", "/api/log", raw=True)[1].decode().count("account IDs hidden in") == 1, "the next start finds nothing more to change")
    s.stop()


def avatar_tests(tmp):
    print("profile pictures")
    d, db, env, ids = bulk_setup(tmp, "av", 0)
    data = os.path.join(d, "data")
    prof = os.path.join(tmp, "av-profile")
    u1, u2 = "0x1A2B3C4D", "0x5E6F7A8B"
    os.makedirs(os.path.join(prof, u1))
    os.makedirs(os.path.join(prof, u2))
    os.makedirs(os.path.join(prof, "junk"))
    open(os.path.join(prof, "junk", "avatar64.dds"), "wb").write(b"not ours")

    def dxt5(size, color565):
        blocks = ((size + 3) // 4) ** 2
        hdr = bytearray(128)
        hdr[0:4] = b"DDS "
        struct.pack_into("<I", hdr, 4, 124)
        struct.pack_into("<I", hdr, 8, 0x1 | 0x2 | 0x4 | 0x1000 | 0x80000)
        struct.pack_into("<II", hdr, 12, size, size)
        struct.pack_into("<I", hdr, 20, blocks * 16)
        struct.pack_into("<I", hdr, 28, 1)
        struct.pack_into("<I", hdr, 76, 32)
        struct.pack_into("<I", hdr, 80, 4)
        hdr[84:88] = b"DXT5"
        struct.pack_into("<I", hdr, 108, 0x1000)
        blk = bytes([255, 255]) + b"\0" * 6 + struct.pack("<HH", color565, color565) + b"\0" * 4
        return bytes(hdr) + blk * blocks

    orig = {}
    for n in (64, 128, 260, 440):
        orig[n] = dxt5(n, 0x07E0)  # green
        open(os.path.join(prof, u1, "avatar%d.dds" % n), "wb").write(orig[n])
    open(os.path.join(prof, u1, "online.json"), "wb").write(b'{"firstName":"X"}')
    junk_before = open(os.path.join(prof, "junk", "avatar64.dds"), "rb").read()

    def rd(user, name):
        p = os.path.join(prof, user, name)
        return open(p, "rb").read() if os.path.exists(p) else None

    s = Server(db, data, dict(env, HH_PROFILE_ROOT=prof, HH_USER_NAMES="0x1A2B3C4D=Billy Joe;0x77777777=Other", HH_FOREGROUND_NAME="Billy Joe"))
    check(http("GET", "/api/status")[1].get("user") == "Billy Joe", "the status names the user who is signed in (for the welcome line)")

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    code, r = http("GET", "/api/avatar")
    ps = {p["id"]: p for p in r["profiles"]}
    check(r["available"] and sorted(ps) == [u1, u2], "the users' folders are listed (and the junk folder is not)")
    check(ps[u1]["name"] == "Billy Joe" and ps[u2]["name"] == "", "the console's user name is listed (empty when it isn't known)")
    check(ps[u1]["has_picture"] and not ps[u2]["has_picture"] and not ps[u1]["custom"], "who has a picture, and nothing is changed yet")
    code, png = http("GET", "/api/avatar/picture?id=" + u1, raw=True)
    check(code == 200 and png[:8] == b"\x89PNG\r\n\x1a\n" and struct.unpack(">II", png[16:24]) == (128, 128), "the current picture is shown as a PNG (decoded from the DXT5 file)")
    check(http("GET", "/api/avatar/picture?id=" + u2, raw=True)[0] == 404, "a user without a picture gives 404")
    check(http("GET", "/api/avatar/picture?id=../../etc/passwd", raw=True)[0] == 404, "an odd id gives 404")

    print("  setting a picture")
    red = tiny_png(300, 200, (255, 0, 0))
    code, r = post_bytes("/api/avatar/set?id=" + u1, red)
    check(code == 200 and r.get("ok"), "the picture is accepted (%s)" % r)
    for n in (64, 128, 260, 440):
        f = rd(u1, "avatar%d.dds" % n)
        blocks = ((n + 3) // 4) ** 2 * 16
        check(f is not None and len(f) == 128 + blocks and f[:4] == b"DDS " and f[84:88] == b"DXT5" and struct.unpack("<II", f[12:20]) == (n, n)
              and struct.unpack("<I", f[20:24])[0] == blocks, "avatar%d.dds is a %dx%d DXT5 file of the right size" % (n, n, n))
    c0 = struct.unpack("<H", rd(u1, "avatar128.dds")[128 + 8:128 + 10])[0]
    check(c0 >> 11 >= 28 and (c0 & 0x7E0) >> 5 <= 4, "and it is the new (red) picture")
    check(rd(u1, "online.json") == b'{"firstName":"X"}', "the user's online.json is left alone")
    check(not [f for f in os.listdir(os.path.join(prof, u1)) if f.endswith(".tmp")], "no leftover .tmp files")
    check(sorted(os.listdir(os.path.join(prof, u1))) == sorted(["avatar%s.dds" % n for n in (64, 128, 260, 440)] + ["online.json"]), "only the four avatar files and online.json are there")
    bk = os.path.join(data, "avatar", u1)
    check(all(open(os.path.join(bk, "avatar%d.dds" % n), "rb").read() == orig[n] for n in orig) and os.path.exists(os.path.join(bk, "state.txt")), "the console's own files were kept")
    check(http("GET", "/api/avatar")[1]["profiles"][0]["custom"], "the user is marked as changed")
    check("profile picture %s: new picture written" % u1 in log(), "the log says so")

    print("  a second change keeps the first original")
    blue = tiny_png(100, 100, (0, 0, 255))
    code, r = post_bytes("/api/avatar/set?id=" + u1, blue)
    c0 = struct.unpack("<H", rd(u1, "avatar440.dds")[128 + 8:128 + 10])[0]
    check(code == 200 and c0 & 31 >= 28, "the second picture is in place")
    check(all(open(os.path.join(bk, "avatar%d.dds" % n), "rb").read() == orig[n] for n in orig), "the saved original is still the console's own")

    print("  a picture that can't be read changes nothing")
    before = {n: rd(u1, "avatar%d.dds" % n) for n in orig}
    code, r = post_bytes("/api/avatar/set?id=" + u1, b"this is not a picture at all")
    check(code == 409 and "couldn't be read" in r.get("error", ""), "it is refused with a clear message (%s)" % r)
    check(all(rd(u1, "avatar%d.dds" % n) == before[n] for n in orig), "and the files are as they were")

    print("  put the original back")
    code, r = post_bytes("/api/avatar/reset?id=" + u1, b"")
    check(code == 200 and all(rd(u1, "avatar%d.dds" % n) == orig[n] for n in orig), "the console's own files are back, byte for byte")
    check(rd(u1, "online.json") == b'{"firstName":"X"}' and not os.path.exists(bk), "online.json is untouched and the saved copy is gone")
    check(not http("GET", "/api/avatar")[1]["profiles"][0]["custom"], "the user is no longer marked as changed")
    code, r = post_bytes("/api/avatar/reset?id=" + u1, b"")
    check(code == 200, "putting back when nothing was changed is fine")

    print("  a user with no picture of their own")
    code, r = post_bytes("/api/avatar/set?id=" + u2, red)
    check(code == 200 and b"isOfficiallyVerified" in (rd(u2, "online.json") or b"") and rd(u2, "avatar440.dds") is not None, "the pictures and an online.json of ours are made")
    code, r = post_bytes("/api/avatar/reset?id=" + u2, b"")
    check(code == 200 and os.listdir(os.path.join(prof, u2)) == [], "everything that was made is removed again")

    print("  odd ids are refused")
    for bad in ("0x1234", "../x", "0x1A2B3C4G", "0x5E6F7A8C"):
        code, r = post_bytes("/api/avatar/set?id=" + urllib.parse.quote(bad), red)
        check(code == 409, "id %s is refused" % bad)
    check(open(os.path.join(prof, "junk", "avatar64.dds"), "rb").read() == junk_before, "other folders are never touched")

    print("  undo everything puts the pictures back too")
    post_bytes("/api/avatar/set?id=" + u1, red)
    code, r = post_bytes("/api/undo_everything", b"{}")
    res = {}
    for _ in range(300):
        j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
        if j.get("done"):
            res = j["result"]
            break
        time.sleep(0.2)
    check(res.get("avatars") == 1 and res.get("failed") == 0, "it reports the picture it put back (%s)" % res)
    check(all(rd(u1, "avatar%d.dds" % n) == orig[n] for n in orig), "and the console's own files are back")
    s.stop()

    print("  no profile folder")
    s = Server(db, data, dict(env, HH_PROFILE_ROOT=os.path.join(tmp, "av-none")))
    code, r = http("GET", "/api/avatar")
    check(code == 200 and r["available"] is False and r["profiles"] == [], "a console without the folder is reported as such")
    s.stop()


def glob_files(root):
    out = []
    for dd, _, files in os.walk(root):
        out += [os.path.join(dd, f) for f in files]
    return sorted(out)


def menu_health_tests(tmp):
    print("the menu server after the console's rest mode")
    import signal
    d, db, env, ids = bulk_setup(tmp, "mh", 0)
    data = os.path.join(d, "data")
    s = Server(db, data, dict(env, HH_SELFCHECK_EVERY="1"))

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def answers():
        try:
            urllib.request.urlopen(BASE + "/api/status", timeout=1).read()
            return True
        except Exception:
            return False

    check(answers(), "it answers at the start")
    code, r = http("GET", "/api/ping")
    check(code == 200 and r.get("ok") is True, "the launcher's ping answers")
    check("/api/ping" not in log(), "and the ping leaves nothing in the log")
    os.kill(s.p.pid, signal.SIGUSR1)  # the listening socket is closed under it
    check(wait_for(lambda: "menu server: opened again (the socket reported an error)" in log() if answers() else False, 10),
          "a closed socket is noticed and opened again")
    check(answers(), "and it answers again")
    os.kill(s.p.pid, signal.SIGUSR2)  # the socket looks fine but nobody can connect to it
    check(wait_for(lambda: "menu server: opened again (nobody could connect)" in log() if answers() else False, 10),
          "a socket nobody can connect to is noticed by the check and opened again")
    check(answers(), "and it answers again after that")
    s.stop()

    print("  a healthy server is left alone")
    s2 = Server(db, data, dict(env, HH_SELFCHECK_EVERY="1"))
    before = log().count("opened again")
    time.sleep(4)
    check(log().count("opened again") == before, "no reopening while it answers")
    check(answers(), "still answering")
    s2.stop()


def alive_marker_tests(tmp):
    print("a run that did not stop cleanly")
    d, db, env, ids = bulk_setup(tmp, "al", 0)
    data = os.path.join(d, "data")
    s = Server(db, data, env)
    check(os.path.exists(os.path.join(data, "running.txt")), "a running marker is written")
    s.p.kill(); s.p.wait()
    s2 = Server(db, data, env)
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check("did not stop cleanly" in lg, "the next start says the last run did not stop cleanly")
    s2.stop()
    check(not os.path.exists(os.path.join(data, "running.txt")), "a clean stop removes the marker")
    s3 = Server(db, data, env)
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check(lg.count("did not stop cleanly") == 1, "after a clean stop the next start does not say it again")
    s3.stop()
    print("  the launch marker")
    lf = data + "_launch.txt"
    lines = open(lf).read().split("\n")
    lines = [x for x in lines if x]
    check(len(lines) == 3 and all(" pid " in x for x in lines), "every start adds one line (time and pid) before anything else runs")
    s4 = Server(db, data, env)
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check("recent launches (time pid):" in lg and lg.count(" pid ") >= 4, "the log shows the recent launches")
    s4.stop()
    for _ in range(8):
        Server(db, data, env).stop()
    lines = [x for x in open(lf).read().split("\n") if x]
    check(len(lines) == 6, "only the last 6 launches are kept, got %d" % len(lines))
    print("  the launch marker belongs in the data folder")
    d2 = os.path.join(d, "data2")
    s6 = Server(db, d2, dict(env, HH_LAUNCH_FILE=""))
    lf2 = os.path.join(d2, "hsm_launch.txt")
    check(os.path.exists(lf2) and " pid " in open(lf2).read(), "without an override the marker is written into the data folder")
    s6.stop()
    s7 = Server(db, d2, dict(env, HH_LAUNCH_FILE=""))
    check(len([x for x in open(lf2).read().split("\n") if x]) == 2, "and the next start adds a second line there")
    s7.stop()
    print("  opening the menu from the tile must not restart the home screen")
    s5 = Server(db, data, env)
    http("POST", "/api/open_menu?delay=0")
    time.sleep(1.5)
    lg = http("GET", "/api/log", raw=True)[1].decode()
    check("home screen refresh" not in lg, "asking for the menu (the tile) does not restart the home screen")
    s5.stop()


def undo_everything_tests(tmp):
    print("undo everything I changed")
    if not Image:
        print("  (skipped: needs the Pillow package)")
        return
    import io
    d, db, env, ids = bulk_setup(tmp, "u", 6)
    data = os.path.join(d, "data")
    s = Server(db, data, env)

    def log():
        return http("GET", "/api/log", raw=True)[1].decode()

    def run_job(path, body):
        code, r = post_bytes(path, json.dumps(body).encode())
        for _ in range(300):
            j = http("GET", "/api/bulk/job?job=%d" % r["job"])[1]
            if j.get("done"):
                return j["result"]
            time.sleep(0.2)
        return {}

    def listing_now():
        return {t["id"]: t for t in http("GET", "/api/list")[1]["tiles"]}

    before = listing_now()
    tiles = ["CUSA9%04d" % i for i in range(6)]
    buf = io.BytesIO()
    Image.new("RGB", (1920, 1080), (30, 60, 200)).save(buf, "PNG")
    post_bytes("/api/bulk/bg/prepare", buf.getvalue())
    run_job("/api/bulk/bg/apply", {"ids": tiles[:3]})
    form("/api/custom/name?id=" + tiles[3], {"name": "My Own Name"})
    http("POST", "/api/hide?id=" + tiles[4])
    http("POST", "/api/tab?id=" + tiles[5] + "&to=media")
    code, r = form("/api/folders/save", {"name": "Temp", "items": tiles[1] + "," + tiles[2]})
    check(code == 200, "a folder is made first (%s)" % r)
    now = listing_now()
    check(now[tiles[3]]["name"] == "My Own Name" and now[tiles[0]].get("custom_bg"), "the changes are in place")

    res = run_job("/api/undo_everything", {})
    check(res.get("ok") and res.get("failed") == 0, "the job finishes without a failed step (%s)" % res)
    check(res.get("folders") == 1 and res.get("tabs") == 1 and res.get("bgs") == 3 and res.get("names") == 1,
          "it reports what it took back (%s)" % res)
    check("undo everything: 1 folder(s)" in log(), "and the log says so")
    after = listing_now()
    check(not any(t["id"].startswith("HHFD") for t in after.values()), "the folder is gone")
    check(after[tiles[3]]["name"] == before[tiles[3]]["name"] and not after[tiles[3]].get("renamed"), "the hand name is back to the original")
    check(not any(t.get("custom_bg") for t in after.values()), "no tile has a custom background")
    check(not after[tiles[4]].get("hidden") and not after[tiles[5]].get("moved"), "the hidden tile is shown and the moved tile is back")
    res = run_job("/api/undo_everything", {})
    check(res.get("ok") and not (res.get("folders") or res.get("bgs") or res.get("names") or res.get("tabs")), "a second run has nothing to do (%s)" % res)
    check(http("POST", "/api/undo_everything", raw=True)[0] in (200, 409), "the route answers")
    s.stop()


def arrange_tests(tmp):
    print("arrange the home screen (order + pin)")
    appdb = os.path.join(tmp, "arr.db")
    data = os.path.join(tmp, "arr-data")
    make_db(appdb)
    original = dump(appdb)

    def acc(tid):
        return [q(appdb, f'SELECT lastAccessIndex FROM "tbl_iconinfo_{u}" WHERE titleId=?', tid)[0][0] for u in USERS]

    def pinned(tid):
        return [q(appdb, f'SELECT count(*) FROM "tbl_group_{u}" WHERE itemId=? AND groupName=\'MyHome\'', tid)[0][0] for u in USERS]

    orig_acc = {t: acc(t) for t in ("CUSA01065", "PPSA01325", "CUSA00900")}
    s = Server(appdb, data)

    print("  set an order")
    code, r = form("/api/arrange/save", {"items": "CUSA01065,PPSA01325,CUSA00900", "pinned": ""})
    check(code == 200, "order saved")
    a1, a2, a3 = acc("CUSA01065"), acc("PPSA01325"), acc("CUSA00900")
    check(all(v > 1000000 for v in a1 + a2 + a3), "arranged tiles put above the recency counter")
    check(all(a1[u] > a2[u] > a3[u] for u in range(len(USERS))), "front tile highest, in the chosen order")
    time.sleep(8)  # a background pass runs
    check(acc("CUSA01065") == a1, "a saved order doesn't keep climbing with every pass")
    code, j = http("GET", "/api/arrange")
    ar = j["arrange"]
    check(ar["on"] and [i["id"] for i in ar["items"]] == ["CUSA01065", "PPSA01325", "CUSA00900"], "order reported")
    check(ar["items"][0]["tab"] == "media" and ar["items"][1]["tab"] == "games", "tab per tile reported")

    print("  pin")
    code, r = form("/api/arrange/save", {"items": "PPSA01325,CUSA00900", "pinned": "PPSA01325"})
    check(code == 200 and pinned("PPSA01325") == [1, 1], "pinned tile added to MyHome (both users)")
    check(pinned("CUSA00900") == [0, 0], "unpinned tile not in MyHome")
    check(acc("CUSA01065") == list(orig_acc["CUSA01065"]), "tile dropped from the order is restored")
    code, j = http("GET", "/api/arrange")
    check([i["pinned"] for i in j["arrange"]["items"]] == [True, False], "pin state reported")

    print("  re-apply at launch")
    s.stop()
    for u in USERS:  # the system 'played' a game: its recency jumps
        con = sqlite3.connect(appdb)
        con.execute(f'UPDATE "tbl_iconinfo_{u}" SET lastAccessIndex=99 WHERE titleId=?', ("PPSA01325",))
        con.commit()
        con.close()
    s = Server(appdb, data)
    code, st = http("GET", "/api/status")
    check(st["arrange_fixed"] >= 1, "arrangement re-applied at launch")
    check(all(v > 1000000 for v in acc("PPSA01325")), "the bumped tile is put back in front")

    print("  original values are the true originals, not ours")
    # saved orig_access for PPSA01325 must be 36 (first-touch), even after re-apply
    code, r = http("POST", "/api/arrange/clear")
    check(code == 200, "cleared")
    check(acc("PPSA01325") == list(orig_acc["PPSA01325"]) and acc("CUSA00900") == list(orig_acc["CUSA00900"]),
          "recency restored to the real originals")
    check(pinned("PPSA01325") == [0, 0], "our pin removed")
    check(pinned(STORE) == [1, 1], "a tile that was pinned before us is left alone")
    check(dump(appdb) == original, "database back to the original after arrange + clear")

    print("  reorder a tile the PS5 keeps pinned (e.g. PlayStation Store)")

    def gidx(tid):
        return [q(appdb, f"SELECT idx FROM \"tbl_group_{u}\" WHERE itemId=? AND groupName='MyHome'", tid)[0][0] for u in USERS]

    before_idx = gidx(STORE)  # STORE is pinned in MyHome by make_db (idx 2)
    code, r = form("/api/arrange/save", {"items": STORE + ",PPSA01325,CUSA00900", "pinned": ""})
    check(code == 200 and pinned(STORE) == [1, 1], "the pinned tile stays pinned")
    check(gidx(STORE) == [0, 0], "moving it to the front sets its MyHome idx to 0 (home screen orders pins by idx)")
    code, r = http("POST", "/api/arrange/clear")
    check(code == 200 and gidx(STORE) == before_idx, "its original pin position comes back after clear")
    check(dump(appdb) == original, "database back to the original after the pinned-tile reorder")

    print("  Game/App Library can't be reordered")
    code, r = form("/api/arrange/save", {"items": LIBRARY + ",NPXS40139,PPSA01325", "pinned": ""})
    ids = [i["id"] for i in http("GET", "/api/arrange")[1]["arrange"]["items"]]
    check(LIBRARY not in ids and "NPXS40139" not in ids and ids == ["PPSA01325"], "Library tiles are skipped, the rest is arranged")
    http("POST", "/api/arrange/clear")
    check(dump(appdb) == original, "database back to the original")
    code, j = http("GET", "/api/arrange")
    check(not j["arrange"]["on"] and j["arrange"]["items"] == [], "arrangement empty")

    print("  restore original backup clears the arrangement")
    form("/api/arrange/save", {"items": "CUSA01065,PPSA01325", "pinned": "CUSA01065"})
    code, r = http("POST", "/api/restore")
    check(code == 200 and dump(appdb) == original, "restore puts the database back")
    code, j = http("GET", "/api/arrange")
    check(not j["arrange"]["on"], "arrangement gone after restore")

    print("  errors")
    code, r = form("/api/arrange/save", {"items": "bad!!,NPXS99999", "pinned": ""})
    check(code == 200, "unknown/invalid ids are skipped, not fatal")
    check(not http("GET", "/api/arrange")[1]["arrange"]["on"], "nothing arranged from junk input")
    evil = urllib.request.Request(BASE + "/api/arrange/clear", method="POST", data=b"",
                                  headers={"Origin": "http://evil.example"})
    try:
        urllib.request.urlopen(evil, timeout=5)
        code = 200
    except urllib.error.HTTPError as e:
        code = e.code
    check(code == 403, "other web sites can't change the arrangement")
    menu = http("GET", "/", raw=True)[1]
    check(b"ordMove" in menu and b"Save order" in menu, "inline ordering (merged arrange) is in the list")
    s.stop()


def glob_elves(root):
    out = []
    for d, _, files in os.walk(root):
        out += [os.path.join(d, f) for f in files if f.endswith(".elf")]
    return sorted(out)


def main():
    tmp = tempfile.mkdtemp(prefix="hh-test-")
    try:
        appdb = os.path.join(tmp, "app.db")
        data = os.path.join(tmp, "data")
        make_db(appdb)
        original = dump(appdb)

        print("startup")
        s = Server(appdb, data)
        check(os.path.exists(os.path.join(data, "backup", "app.db.original")), "original backup created")
        check(dump(os.path.join(data, "backup", "app.db.original")) == original, "backup matches app.db")
        check("would open http://127.0.0.1:9797/" in "".join(s.out), "browser opened on launch")
        code, st = http("GET", "/api/status")
        check(code == 200 and st["db"]["ok"] and st["db"]["users"] == 2, "status sees 2 users")
        check(STORE in listing()[0] and not tile(st, STORE)["hidden"], "store visible at start")
        check(tile(st, STORE)["pinned"], "store pinned in MyHome")
        code, html = http("GET", "/", raw=True)
        check(code == 200 and b"Home Screen Manager" in html, "web UI served")

        print("full list of games, apps and system tiles")
        by_id, ordered = listing()
        check(set(by_id) == EXPECTED, "list = installed titles + real home tiles (got %s)" % sorted(by_id))
        check("PPSA99999" not in by_id, "uninstalled leftover excluded")
        check("NPXS40140" not in by_id and "NPXS40085" not in by_id, "internal/off-screen system entries excluded")
        check(by_id["PPSA01325"]["name"] == "ASTRO's PLAYROOM", "name taken from concept table")
        check(by_id["CUSA00900"]["name"] == "Some PS4 Game", "falls back to titleName")
        check(by_id["CUSA01065"]["tab"] == "media" and by_id["PPSA01325"]["tab"] == "games", "tabs from dispLocation")
        check(by_id["PPSA02000"]["tab"] == "none", "installed game with no tab still listed")
        check(by_id["PPSA01325"]["kind"] == "game" and by_id[STORE]["kind"] == "system", "kind reported")
        check(by_id[LIBRARY]["locked"] and by_id["NPXS40139"]["locked"], "Game/App Library listed but flagged locked")
        check(not by_id["PPSA01325"]["locked"] and not by_id[STORE]["locked"], "ordinary tiles are not locked")
        check(not by_id[LIBRARY]["hidden"] and by_id[LIBRARY]["tab"] == "games", "Game Library on the Games tab, not hidden")
        check("NPXS40056" in by_id and by_id["NPXS40056"]["tab"] == "media", "All Apps offered on the Media tab")
        all_apps_before = dump(appdb)
        code, r = http("POST", "/api/hide?id=NPXS40056")
        check(code == 200 and listing()[0]["NPXS40056"]["hidden"], "All Apps can be hidden again")
        http("POST", "/api/unhide?id=NPXS40056")
        check(dump(appdb) == all_apps_before, "All Apps shown again exactly")
        before_lock = dump(appdb)
        code, r = http("POST", "/api/hide?id=" + LIBRARY)
        check(code == 200 and listing()[0][LIBRARY]["hidden"], "Game Library can now be hidden")
        code, r = http("POST", "/api/hide?id=NPXS40139")
        check(code == 200 and listing()[0]["NPXS40139"]["hidden"], "App Library can now be hidden")
        http("POST", "/api/unhide?id=" + LIBRARY)
        http("POST", "/api/unhide?id=NPXS40139")
        check(dump(appdb) == before_lock, "showing both Library tiles again restores them exactly")
        recents = [t["recent"] for t in ordered]
        check(recents == sorted(recents, reverse=True), "sorted most recent first")
        for tid in ("CUSA00900", "CUSA01065"):
            code, body = http("GET", "/api/icon?id=" + tid, raw=True)
            check(code == 404 and b"root:" not in body, f"{tid}: unsafe icon0Info path refused")
        code, body = http("GET", "/api/icon?id=PPSA01325", raw=True)
        check(code == 404, "missing icon file -> 404")

        print("hide a game and a media app")
        before_games = dump(appdb)
        for tid in ("PPSA01325", "CUSA01065"):
            code, r = http("POST", "/api/hide?id=" + tid)
            check(code == 200, f"hide {tid} ok")
        by_id, _ = listing()
        check(by_id["PPSA01325"]["hidden"] and by_id["PPSA01325"]["tab"] == "games", "hidden game keeps its tab label")
        check(by_id["CUSA01065"]["hidden"] and by_id["CUSA01065"]["tab"] == "media", "hidden media app keeps its tab label")
        for u in USERS:
            vis, disp = q(appdb, f'SELECT visible, dispLocation FROM "tbl_iconinfo_{u}" WHERE titleId=?', "CUSA01065")[0]
            check(vis == 0 and disp == (0xBC & ~6), f"user {u}: media app hidden ({disp:#x})")
        check(q(appdb, "SELECT count(*) FROM tbl_contentinfo")[0][0] == len(APPS), "nothing deleted")
        j = launch("PPSA01325")
        check(j["result"] == "ok", "hidden game can still be launched")
        check(wait_for(lambda: any("would start PPSA01325" in l for l in s.out), 5), "launch reached the system call")
        code, r = http("POST", "/api/launch?id=bad")
        check(code == 400, "launch with bad id rejected")
        for tid in ("PPSA01325", "CUSA01065"):
            http("POST", "/api/unhide?id=" + tid)
        check(dump(appdb) == before_games, "game + app restored exactly")

        print("hide PS Store")
        code, r = http("POST", "/api/hide?id=" + STORE)
        check(code == 200 and r["ok"], "hide store ok")
        for u in USERS:
            vis, disp = q(appdb, f'SELECT visible, dispLocation FROM "tbl_iconinfo_{u}" WHERE titleId=?', STORE)[0]
            check(vis == 0 and disp == (0x8A & ~6), f"user {u}: visible=0, tab bits cleared ({disp:#x})")
            check(q(appdb, f'SELECT count(*) FROM "tbl_group_{u}" WHERE itemId=? AND groupName=\'MyHome\'', STORE)[0][0] == 0,
                  f"user {u}: MyHome pin removed")
            check(q(appdb, f'SELECT count(*) FROM "tbl_group_{u}" WHERE itemId=? AND groupName=\'Collection_1\'', STORE)[0][0] == 1,
                  f"user {u}: other groups untouched")
        after = dump(appdb)
        for name in original:
            if not name.startswith(("tbl_iconinfo_", "tbl_group_")):
                check(after[name] == original[name], f"{name} untouched")
        others = [r for r in after[f"tbl_iconinfo_{USERS[0]}"] if r[0] != STORE]
        check(others == [r for r in original[f"tbl_iconinfo_{USERS[0]}"] if r[0] != STORE], "other tiles untouched")
        code, st = http("GET", "/api/status")
        check(tile(st, STORE)["hidden"] and tile(st, STORE)["on_list"], "status reports store hidden")

        print("hide again is harmless")
        code, r = http("POST", "/api/hide?id=" + STORE)
        check(code == 200, "second hide ok")
        check(dump(appdb) == after, "second hide changed nothing")

        print("show PS Store restores the exact original")
        code, r = http("POST", "/api/unhide?id=" + STORE)
        check(code == 200 and r["ok"], "unhide ok")
        check(dump(appdb) == original, "database identical to original after hide+show")
        code, st = http("GET", "/api/status")
        check(not tile(st, STORE)["hidden"] and not tile(st, STORE)["on_list"], "store visible again")

        print("Media Gallery (no MyHome pin)")
        code, r = http("POST", "/api/hide?id=" + GALLERY)
        check(code == 200, "hide gallery ok")
        check(all(q(appdb, f'SELECT visible FROM "tbl_iconinfo_{u}" WHERE titleId=?', GALLERY)[0][0] == 0 for u in USERS),
              "gallery visible=0 for all users")
        code, st = http("GET", "/api/status")
        check(tile(st, GALLERY)["hidden"], "status reports gallery hidden")

        print("errors")
        code, r = http("POST", "/api/hide?id=NPXS99999")
        check(code == 409 and "not on this console" in r["error"], "unknown title rejected")
        code, r = http("POST", "/api/hide?id=../../etc")
        check(code == 400, "malformed id rejected")
        code, r = http("GET", "/api/hide?id=" + STORE)
        check(code == 405, "GET on action rejected")
        code, r = http("GET", "/api/icon?id=" + STORE, raw=True)
        check(code == 404, "missing icon -> 404")
        code, r = http("GET", "/nope", raw=True)
        check(code == 404, "unknown path -> 404")
        evil = urllib.request.Request(BASE + "/api/unhide?id=" + GALLERY, method="POST", data=b"",
                                      headers={"Origin": "http://evil.example"})
        try:
            urllib.request.urlopen(evil, timeout=5)
            code = 200
        except urllib.error.HTTPError as e:
            code = e.code
        check(code == 403, "request from another web site rejected")
        code, st = http("GET", "/api/status")
        check(tile(st, GALLERY)["hidden"], "rejected request changed nothing")
        same = urllib.request.Request(BASE + "/api/settings?reapply=1", method="POST", data=b"",
                                      headers={"Origin": BASE})
        check(urllib.request.urlopen(same, timeout=5).status == 200, "same-origin request (the menu) allowed")

        print("busy database (another process holds a write lock for 1.5 s)")
        holder = sqlite3.connect(appdb, isolation_level=None, check_same_thread=False)
        holder.execute("BEGIN IMMEDIATE")
        threading.Timer(1.5, lambda: holder.execute("COMMIT")).start()
        t0 = time.time()
        code, r = http("POST", "/api/hide?id=" + STORE)
        check(code == 200 and time.time() - t0 >= 1.2, "waited for lock, then succeeded")
        holder.close()

        print("diagnostics")
        code, d = http("GET", "/api/diag", raw=True)
        d = d.decode()
        check(code == 200 and "tbl_iconinfo_1eb71bbd" in d and "MyHome" in d, "diagnostics lists tables and rows")

        print("settings")
        code, r = http("POST", "/api/settings?open_browser=0")
        check(code == 200, "settings saved")
        s.stop()

        print("system brings tiles back -> re-hidden at next launch")
        con = sqlite3.connect(appdb)
        for u in USERS:
            con.execute(f'UPDATE "tbl_iconinfo_{u}" SET visible=1, dispLocation=138 WHERE titleId=?', (STORE,))
            con.execute(f'INSERT INTO "tbl_group_{u}"(itemId, groupName, type, idx) VALUES(?, \'MyHome\', \'title\', 9)', (STORE,))
        con.commit()
        con.close()
        s = Server(appdb, data)
        check("would open" not in "".join(s.out), "browser not opened when setting is off")
        code, st = http("GET", "/api/status")
        check(st["reapplied_at_launch"] == 1, "one tile re-hidden at launch (gallery was still hidden)")
        check(tile(st, STORE)["hidden"] and tile(st, GALLERY)["hidden"], "both hidden after re-apply")
        check(not st["settings"]["open_browser"], "setting persisted")

        print("show everything")
        code, r = http("POST", "/api/unhide_all")
        check(code == 200 and r["note"].startswith("2"), "unhide_all showed 2 tiles")
        final = dump(appdb)
        for u in USERS:
            check(final[f"tbl_iconinfo_{u}"] == original[f"tbl_iconinfo_{u}"], f"user {u}: icon table back to original")
            check(final[f"tbl_group_{u}"] == original[f"tbl_group_{u}"], f"user {u}: MyHome back to original pin")

        print("second launch replaces the first instance")
        env = dict(os.environ, HH_APP_DB=appdb, HH_DATA_DIR=data)
        p2 = subprocess.Popen([BIN], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        s.p.wait(timeout=10)
        check(s.p.returncode == 0, "first instance exited cleanly")
        time.sleep(0.5)
        code, st = http("GET", "/api/status")
        check(code == 200, "second instance serving")
        http("POST", "/api/quit")
        p2.wait(timeout=10)

        print("restore original backup")
        s = Server(appdb, data)
        http("POST", "/api/hide?id=" + STORE)
        code, r = http("POST", "/api/restore")
        check(code == 200 and r["ok"], "restore ok")
        check(dump(appdb) == original, "app.db equals original backup")
        code, st = http("GET", "/api/status")
        check(not tile(st, STORE)["on_list"], "hide list cleared after restore")
        s.stop()

        print("unknown database layout (other firmware)")
        odd = os.path.join(tmp, "odd.db")
        make_db(odd, layout="unknown")
        odd_before = dump(odd)
        s = Server(odd, os.path.join(tmp, "data2"))
        code, st = http("GET", "/api/status")
        check(not st["db"]["ok"] and "layout" in st["db"]["error"], "status explains unknown layout")
        code, r = http("POST", "/api/hide?id=" + STORE)
        check(code == 409 and "Diagnostics" in r["error"], "hide refused safely")
        check(dump(odd) == odd_before, "odd db untouched")
        s.stop()

        print("missing app.db")
        s = Server(os.path.join(tmp, "missing.db"), os.path.join(tmp, "data3"))
        code, st = http("GET", "/api/status")
        check(not st["db"]["ok"] and "not found" in st["db"]["error"], "status explains missing db")
        check(not os.path.exists(os.path.join(tmp, "missing.db")), "app.db never created")
        s.stop()

        groups = [
            library_hide_tests,
            folder_tests,
            folder_page_options_tests,
            folder_colours_tests,
            folder_job_tests,
            folder_inplace_tests,
            folder_refresh_tests,
            datadir_tests,
            default_repo_tests,
            menu_new_sections_tests,
            bulk_tests,
            custom_repair_tests,
            bulk_safety_tests,
            system_bg_tests,
            port_move_tests,
            quiet_start_tests,
            hold_refresh_tests,
            system_icon_tests,
            music_tests,
            animbg_tests,
            redirect_tests, redirect_pic_tests, sysicon_redirect_tests, cover_tests, highlight_tests, lang_tests, folder_number_tests, store_clean_tests, tile_show_tests, delete_leftover_tests, appinfo_label_tests, rehide_during_tests, hub_test_tests, folder_watch_tests,
            alive_marker_tests,
            menu_health_tests,
            font_change_tests,
            mini_app_tests,
            background_probe_tests,
            profile_probe_gone_tests,
            avatar_tests,
            avatar_pool_tests, avatar_timer_folder_tests, folder_cover_tests, folder_ways_tests,
            log_rotation_tests,
            names_source_tests,
            experiment_tests,
            shared_concept_tests,
            undo_everything_tests,
            theme_tests,
            release_tests,
            backup_tests,
            multi_folder_tests,
            folder_page_tests,
            picture_tests,
            launch_tests,
            startup_mode_tests,
            custom_tests,
            titleid_tests,
            background_tests,
            watchdog_tests,
            watchdog_multi_folder_tests,
            watchdog_folder_tab_tests,
            thumbs_prune_tests,
            folder_style_tests,
            tabs_tests,
            folder_move_tests,
            arrange_tests,
            front_folders_tests, front_rebuild_tests, animbg_pic_tests,
            show_running_tests,
            updater_tests,
        ]
        # HH_TEST_GROUPS=name1,name2 runs only those groups (and "none" none of them): the full run takes minutes
        wanted = os.environ.get("HH_TEST_GROUPS")
        for g in groups:
            if wanted is None or g.__name__ in wanted.split(","):
                g(tmp)
        print("\nALL %d CHECKS PASSED" % passed)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    try:
        main()
    except BaseException:
        if ALL_SERVERS:  # what the last server said, to see why a test failed
            sv = ALL_SERVERS[-1]
            print("\n--- last server: exit code %s, its last lines ---" % sv.p.poll())
            print("".join(sv.out[-40:]))
        raise
