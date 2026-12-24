"""Builds web/lang/en.json: every English text the menu and folder page can show.
Run: python3 tools/lang_en.py .   (from the source folder)"""
import re, sys, json, os, subprocess, tempfile
sys.path.insert(0, os.path.dirname(__file__))
from lang_units import units
root = sys.argv[1] if len(sys.argv) > 1 else "."; S = os.path.dirname(os.path.abspath(__file__))
CH = os.path.join(tempfile.mkdtemp(), "ch.json")
allu = {}
# picked up from code but never shown as text, or kept in English (language names, game-name words, addresses, file names)
SKIP = {"Body", "Chosen", "File", "Msg", "Pool", "State", "Users", "Enter", "Escape",
        "Remastered", "Definitive Edition", "Deluxe Edition", "Game of the Year Edition", "Complete Edition", "Director's Cut",
        "English", "Deutsch", "Français", "Español", "Português", "Italiano", "Türkçe",
        "http://{1}:{2}", "https://example.com", "owner/name", "yourname/HomeScreenManager", "HomeScreenManager-backup-….zip",
        "backup init: {1}", "backup step: {1}", "banner show {1}", "{1} Open", "checked disabled"}
# class names used by the pages: a text made only of these is a class list, not something shown
CSSW = set()
for _pg in ("index.html", "folder.html"):
    _s = open(os.path.join(root, "web", _pg), encoding="utf-8").read()
    for _st in re.findall(r"<style[^>]*>(.*?)</style>", _s, re.S): CSSW.update(re.findall(r"\.([a-zA-Z][\w-]*)", _st))
    for _c in re.findall(r'class="([^"]*)"', _s): CSSW.update(_c.split())
DROPPED = set()
def add(u, src):
    u = u.strip()
    if src == "extra": allu.setdefault(u, src); return  # listed by hand: always kept
    if len(u) < 2 or u in SKIP or u[0] == ")": return
    if re.fullmatch(r"[a-z][\w -]*", u) and all(w in CSSW for w in u.split()): DROPPED.add(u); return
    if re.search(r"^[#.\[][\w-]|^[a-z]+(\[|#|\.)|data-|^[a-z_]+$|^/api|^\w+\(|=>|;$|^[a-z]+:[a-z]", u): return  # code, selectors
    if "Wie die Konsole" in u or u in ("Comme la console","Igual que la consola","Igual ao console","Come la console","Konsolla aynı"): return
    allu.setdefault(u, src)
for page in ("index.html", "folder.html"):
    s = open(os.path.join(root, "web", page), encoding="utf-8").read()
    body = re.sub(r"<script[^>]*>.*?</script>|<style[^>]*>.*?</style>|<head>.*?</head>", "", s, flags=re.S)
    for u in units(body): add(u, page + ":html")
    subprocess.run(["python3", os.path.join(S, "lang_jschains.py"), os.path.join(root, "web", page), CH], capture_output=True)
    for c in json.load(open(CH)):
        for u in units(c): add(u, page + ":js")
# server texts: send_error / ferr / cerr / snprintf(h->err ...) / "message" strings
for f in sorted(os.listdir(os.path.join(root, "src"))):
    if not f.endswith(".c") or f.startswith("platform_") or f == "datadir.c": continue  # those notes go to the log and diagnostics
    s = open(os.path.join(root, "src", f), encoding="utf-8").read()
    for m in re.finditer(r'(?:send_error\(fd, \d+,|ferr\(h,|cerr\(h,|serr\(h,|set_err\(h,|snprintf\(h->err, sizeof\(h->err\),|snprintf\(err, errsz,|snprintf\(err, sizeof\(err\),|send_ok\(fd,|snprintf\(note, \w+,|set_phase\("\w+",)\s*((?:"(?:[^"\\]|\\.)*"\s*)+)', s):
        txt = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1))).replace('\\"', '"').replace("\\n", " ")
        n = [0]
        def ph(x):
            n[0] += 1; return "{%d}" % n[0]
        txt = re.sub(r"%(?:\d+\$)?[-+ #0]*\d*(?:\.\d+)?(?:l{0,2}|z)[sdiuxXfc]", ph, txt).replace("%%", "%")
        if re.search(r"[A-Za-z]{3} [A-Za-z]", txt): add(re.sub(r"\s+", " ", txt).strip(), "src/" + f)
for u in json.load(open(os.path.join(root, "tools", "i18n_extra.json"), encoding="utf-8")): add(u, "extra")
def redundant(u):
    if "<" not in u: return False
    outside = re.sub(r"<(\w+)[^>]*>.*?</\1>|<[^>]*>|\{\d+\}|&nbsp;", " ", u)
    if re.search(r"[A-Za-z]{2}", outside): return False
    inner = [re.sub(r"\s+", " ", re.sub(r"<[^>]*>", "", x)).strip() for _, x in re.findall(r"<(\w+)[^>]*>(.*?)</\1>", u)]
    return all((not re.search(r"[A-Za-z]{2}", x)) or x in allu for x in inner)
for u in [u for u in allu if redundant(u)]: del allu[u]
json.dump(sorted(allu), open(os.path.join(root, "web", "lang", "en.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
if os.environ.get('SHOWDROP'): print(sorted(DROPPED))
from collections import Counter
print(len(allu), Counter(v.split(":")[0] for v in allu.values()))
