"""Turn page texts (HTML fragments with {n} placeholders) into translation units, the way i18n.js looks them up."""
import re, html
from html.parser import HTMLParser
INLINE = {"b","i","em","strong","br","code","a","span","small","u","sub","sup","kbd"}
VOID = {"br","img","input","hr","meta","link"}
SKIP = {"script","style","textarea","svg","code"}
KEEP_ENT = {"nbsp":"&nbsp;","amp":"&amp;","lt":"&lt;","gt":"&gt;"}

class Node:
    def __init__(s, tag, attrs, parent): s.tag, s.attrs, s.parent, s.kids = tag, attrs, parent, []
class P(HTMLParser):
    def __init__(s):
        super().__init__(convert_charrefs=False); s.root = Node("#root", [], None); s.cur = s.root
    def handle_starttag(s, t, a):
        n = Node(t, a, s.cur); s.cur.kids.append(n)
        if t not in VOID: s.cur = n
    def handle_startendtag(s, t, a): s.cur.kids.append(Node(t, a, s.cur))
    def handle_endtag(s, t):
        c = s.cur
        while c is not s.root and c.tag != t: c = c.parent
        if c is not s.root: s.cur = c.parent
    def text(s, d):
        if s.cur.kids and isinstance(s.cur.kids[-1], str): s.cur.kids[-1] += d
        else: s.cur.kids.append(d)
    def handle_data(s, d): s.text(d)
    def handle_entityref(s, name): s.text(KEEP_ENT.get(name) or html.unescape("&%s;" % name))
    def handle_charref(s, name): s.text(html.unescape("&#%s;" % name))

def ser(n):
    if isinstance(n, str): return n
    a = "".join(' %s="%s"' % (k, (v or "").replace('"', "&quot;")) for k, v in n.attrs)
    if n.tag in VOID: return "<%s%s>" % (n.tag, a)
    return "<%s%s>%s</%s>" % (n.tag, a, "".join(ser(k) for k in n.kids), n.tag)
def norm(s): return re.sub(r"\s+", " ", s).strip()
def texty(s):
    t = re.sub(r"<[^>]*>|\{\d+\}|&nbsp;", " ", s)
    return re.search(r"[A-Za-z]{2}", t) is not None
def renum(s):
    m = {}
    def f(x):
        k = x.group(0)
        if k not in m: m[k] = "{%d}" % (len(m) + 1)
        return m[k]
    return re.sub(r"\{\d+\}", f, s)
def inline_only(n):
    els = [k for k in n.kids if not isinstance(k, str)]
    return bool(els) and all(k.tag in INLINE and not dict(k.attrs).get("id") for k in els)
def walk(n, out):
    if isinstance(n, str):
        t = norm(html.unescape(n.replace("&nbsp;", " ")))
        if texty(t): out.append(renum(t))
        return
    if n.tag in SKIP: return
    for k, v in n.attrs:
        if k in ("placeholder", "title", "aria-label") and v and texty(v): out.append(renum(norm(v)))
    if inline_only(n):
        inner = norm("".join(ser(k) for k in n.kids))
        if texty(re.sub(r"<[^>]*>.*?</[^>]*>", "", inner)) or True:
            out.append(renum(inner))
    for k in n.kids: walk(k, out)
def units(fragment):
    p = P(); p.feed(fragment); p.close()
    out = []
    for k in p.root.kids: walk(k, out)
    # the root itself acts like an element whose content may be inline-only
    if inline_only(p.root): out.append(renum(norm("".join(ser(k) for k in p.root.kids))))
    return [u for u in out if texty(u) and not re.fullmatch(r"[\s{}\d.,:;()·|/-]*", re.sub(r"<[^>]*>", "", u))]
