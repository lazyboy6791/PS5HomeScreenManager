"""Find the texts the page scripts build by joining strings with +.
Each joined text becomes one key; a part that is not a fixed string becomes {1}, {2}, ...
A part like (n === 1 ? 'game was' : 'games were') gives one key per choice.
Run: python3 tools/lang_jschains.py page.html out.json"""
import re, sys, json, itertools

src = open(sys.argv[1], encoding="utf-8").read()
js = "\n".join(re.findall(r"<script>(.*?)</script>", src, re.S)) if sys.argv[1].endswith(".html") else src
js = re.sub(r"/\*.*?\*/", " ", js, flags=re.S)
js = re.sub(r"(?m)^\s*//.*$", " ", js)
tok = re.compile(r"""'(?:[^'\\\n]|\\.)*'|"(?:[^"\\\n]|\\.)*"|\+|[(),;:?{}\[\]]|[^'"+(),;:?{}\[\]\s]+|\s+""")
toks = [t for t in tok.findall(js) if not t.isspace()]

def unq(t):
    return re.sub(r"\\(u[0-9a-fA-F]{4}|.)", lambda m: chr(int(m.group(1)[1:], 16)) if m.group(1)[0] == "u" and len(m.group(1)) == 5 else {"n": "\n", "t": "\t"}.get(m.group(1), m.group(1)), t[1:-1])

class G:  # a bracket group
    def __init__(s, o): s.o, s.kids = o, []
def tree(ts):
    root = G(""); st = [root]
    for t in ts:
        if t in "([{": g = G(t); st[-1].kids.append(g); st.append(g)
        elif t in ")]}":
            if len(st) > 1: st.pop()
        else: st[-1].kids.append(t)
    return root

def is_str(x): return isinstance(x, str) and x[:1] in "'\""
def joins(x): return isinstance(x, G) and x.o in "([" or isinstance(x, str) and re.fullmatch(r"[\w$.]+", x) is not None

def operands(items):
    """split a group's items into runs of 'operand (+ operand)*'"""
    runs, cur, op, last_plus = [], [], [], False
    def end_op():
        nonlocal op
        if op: cur.append(op); op = []
    for x in items:
        if x == "+": end_op(); last_plus = True; continue
        if is_str(x):
            if op and not last_plus: end_op(); runs.append(cur); cur = []
            end_op(); cur.append([x]); last_plus = False; continue
        if joins(x) and (last_plus or op):
            op.append(x); last_plus = False; continue
        if joins(x) and not cur:
            op.append(x); continue
        # anything else ends the run
        end_op()
        if cur: runs.append(cur)
        cur, last_plus = [], False
        if joins(x): op.append(x)
    end_op()
    if cur: runs.append(cur)
    return runs

def choices(g):
    """(c ? 'a' : 'b') or (c ? 'a' : d ? 'b' : 'c') with fixed-string answers -> ['a', 'b', ...]; else None"""
    if not (isinstance(g, G) and g.o == "(" and "?" in g.kids): return None
    parts, cur = [], []
    for x in g.kids:
        if x in ("?", ":"): parts.append(cur); cur = []
        else: cur.append(x)
    parts.append(cur)
    answers = parts[1::2] + [parts[-1]]
    out = []
    for a in answers:
        if not a or not all(is_str(y) or y == "+" for y in a): return None
        out.append("".join(unq(y) for y in a if y != "+"))
    return out

found = []
def walk(g):
    for run in operands(g.kids):
        if not any(len(o) == 1 and is_str(o[0]) for o in run): continue
        opts = []
        for o in run:
            if len(o) == 1 and is_str(o[0]): opts.append([unq(o[0])])
            elif len(o) == 1 and choices(o[0]): opts.append(choices(o[0]))
            else: opts.append([None])
        combos = list(itertools.product(*opts))[:16]
        for c in combos:
            s, n = "", 0
            for p in c:
                if p is None: n += 1; s += "{%d}" % n
                else: s += p
            found.append(s)
    for x in g.kids:
        if isinstance(x, G): walk(x)
walk(tree(toks))
# plural(n, 'game', 'games') shows "3 games"
S1 = r"""('(?:[^'\\\n]|\\.)*'|"(?:[^"\\\n]|\\.)*")"""
out = []
for m in re.finditer(r"plural\([^,]+,\s*" + S1 + r"\s*,\s*" + S1 + r"\s*\)", js):
    for w in (unq(m.group(1)), unq(m.group(2))):
        if "{1} " + w not in out: out.append("{1} " + w)
for s in found:
    if re.search(r"[A-Za-z]{3,} [A-Za-z]", s.replace("{", "")) or re.match(r"^[A-Z][a-z]+( [A-Za-z]+)*[.!?…]?$", s):
        if s not in out: out.append(s)
json.dump(out, open(sys.argv[2], "w"), indent=0, ensure_ascii=False)
print(len(out))
