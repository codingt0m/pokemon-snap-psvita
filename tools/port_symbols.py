"""Finds the functions of the French ROM from the US symbol list, and writes recomp/snap.fr.syms.toml.

Both versions share about 95% of their code, moved by a few hundred bytes. Functions are compared
with their addresses blanked out; the code between two matches is cut at its returns.
Every call in the French code is then checked against the result. Holds names, addresses and
sizes only. Usage: python -I tools/port_symbols.py
"""
import bisect
import hashlib
import struct
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SHA1 = {"USA": "edc7c49cc568c045fe48be0d18011c30f393cbaf", "France": "9ee1ed91ad6e00cc50e1a1513a256ccceb9a41df"}
OVERLAY_TABLE = {"USA": 0x57580, "France": 0x572A0}  # 30 entries of 9 words, in .app_render
JR_RA, NOP = 0x03E00008, 0


def load(version):
    data = (ROOT / f"roms/Pokemon Snap ({version}).z64").read_bytes()
    if hashlib.sha1(data).hexdigest() != SHA1[version]:
        sys.exit(f"Unexpected {version} ROM")
    return data


def words(rom, start, size):
    return struct.unpack_from(f">{size // 4}I", rom, start)


def masked(ws):
    out = []
    for w in ws:
        op = w >> 26
        if op in (2, 3):
            w &= 0xFC000000  # jump target
        elif op >= 8 and not 16 <= op <= 23:
            w &= 0xFFFF0000  # immediate, or half of an address
        out.append(w)
    return out


def branch_target(w, i):
    """Index of the word a branch at index i goes to, or None."""
    op = w >> 26
    if op == 1 or 4 <= op <= 7 or 20 <= op <= 23 or (op == 17 and (w >> 21) & 31 == 8):
        return i + 1 + ((w & 0xFFFF) ^ 0x8000) - 0x8000
    return None


def split(ws, a, b):
    """Cuts words a..b into functions, at each return that no branch jumps over."""
    found = []
    while a < b:
        if ws[a] == NOP:
            a += 1
            continue
        far, i = a, a
        while i < b:
            target = branch_target(ws[i], i)
            if target is not None and target < b:
                far = max(far, target)
            i += 1
            if ws[i - 1] == JR_RA and i > far:
                i += 1  # delay slot
                break
        found.append((a, min(i, b)))
        a = i
    return found


def match(us, functions, fr):
    """[(name or None, start, end)] in fr. us, fr: words of the section's code."""
    mu, mf = masked(us), masked(fr)
    fu, ff = struct.pack(f"{len(mu)}I", *mu), struct.pack(f"{len(mf)}I", *mf)

    def find_all(pattern, lo, hi):
        at = ff.find(pattern, lo * 4, hi * 4)
        while at != -1:
            if at % 4 == 0:
                yield at // 4
            at = ff.find(pattern, at + 1, hi * 4)

    # Anchors: long functions found exactly once on both sides, in increasing order.
    anchors = [(-1, 0, 0)]
    for k, (_, a, b) in enumerate(functions):
        pattern = fu[a * 4:b * 4]
        if b - a >= 8 and fu.count(pattern) == 1:
            hits = list(find_all(pattern, 0, len(fr)))
            if len(hits) == 1 and hits[0] >= anchors[-1][2]:
                anchors.append((k, hits[0], hits[0] + b - a))
    anchors.append((len(functions), len(fr), len(fr)))

    out = []
    for (k0, _, lo), (k1, hi, hi_end) in zip(anchors, anchors[1:]):
        waiting, at = list(range(k0 + 1, k1)), lo  # between anchors: in order, then what is left by rank
        lost, start = [], lo

        def close(until):
            pieces = split(fr, start, until)
            same = len(pieces) == len(lost)
            out.extend((functions[lost[i]][0] if same else None, *p) for i, p in enumerate(pieces))

        for k in waiting:
            name, a, b = functions[k]
            hit = next(find_all(fu[a * 4:b * 4], at, hi), None) if b - a >= 4 or not lost else None
            # A match must begin where a function can begin.
            if hit is not None and hit > at and split(fr, at, hit) and split(fr, at, hit)[-1][1] > hit:
                hit = None
            if hit is None:
                lost.append(k)
                continue
            close(hit)
            out.append((name, hit, hit + b - a))
            lost, start = [], hit + b - a
            at = start
        close(hi)
        if k1 < len(functions):
            out.append((functions[k1][0], hi, hi_end))
    return out


def sections():
    us, fr = load("USA"), load("France")
    symbols = tomllib.loads((ROOT / "recomp/snap.syms.toml").read_text())["section"]
    table = {}
    for i in range(30):
        a = struct.unpack_from(">9I", us, OVERLAY_TABLE["USA"] + i * 36)
        b = struct.unpack_from(">9I", fr, OVERLAY_TABLE["France"] + i * 36)
        table[a[0]] = (b[0], b[2], b[1] - b[0], b[4] - b[3])  # ROM, RAM, size, code size
    moved = -0x300  # .main is that much shorter; wrong values fail the call checks
    first = min(v[0] for v in table.values() if v[1] == 0x800BF3C0)  # .more_funcs follows .app_render
    table[0x1000] = (0x1000, 0x80000400, 0x45270 + moved, None)
    table[0x46270] = (0x46270 + moved, None, first - 0x46270 - moved, None)

    result = []
    for s in symbols:
        rom, ram, size, code = table[s["rom"]]
        functions = [(f["name"], (f["vram"] - s["vram"]) // 4, (f["vram"] - s["vram"] + f["size"]) // 4)
                     for f in sorted(s["functions"], key=lambda f: f["vram"])]
        # Several names for one address (sinf, fsin): match once, then give all of them back.
        alias = {}
        for f in functions:
            alias.setdefault(f[1], []).append(f[0])
        functions = [f for f in functions if alias[f[1]][0] == f[0]]
        end = functions[-1][2]
        us_words = words(us, s["rom"], end * 4)
        if code is None:  # no table entry: the last function's match gives the end
            whole = words(fr, rom, size)
            tail = masked(us_words[functions[-1][1]:])
            m = masked(whole)
            code = 4 * next(i + len(tail) for i in range(len(m)) if m[i:i + len(tail)] == tail)
        fr_words = words(fr, rom, code)
        result.append({"name": s["name"], "rom": rom, "ram": ram, "size": size, "us": s, "us_words": us_words,
                       "words": fr_words, "functions": match(us_words, functions, fr_words), "us_functions": functions,
                       "alias": {names[0]: names for names in alias.values()}})
    return result


def calls(ws, a, b):
    return [(i, 0x80000000 | (ws[i] & 0x3FFFFFF) << 2) for i in range(a, b) if ws[i] >> 26 == 3]


def main():
    result = sections()
    # .app_render has no table entry: calls made by matched functions vote for its address.
    app = next(s for s in result if s["ram"] is None)
    votes = {}
    starts = {n: a for n, a, _ in app["functions"]}
    by_us = {app["us"]["vram"] + a * 4: n for n, a, _ in app["us_functions"]}
    pairs = []
    for s in result:
        old = {n: (a, b) for n, a, b in s["us_functions"]}
        for name, a, b in s["functions"]:
            if name and masked(s["us_words"][slice(*old[name])]) == masked(s["words"][a:b]):
                shift = old[name][0]
                for (_, t_us), (_, t_fr) in zip(calls(s["us_words"], *old[name]), calls(s["words"], a, b)):
                    pairs.append((name, t_us, t_fr))
                    if t_us in by_us and by_us[t_us] in starts:
                        v = t_fr - starts[by_us[t_us]] * 4
                        votes[v] = votes.get(v, 0) + 1
    app["ram"] = max(votes, key=votes.get)

    # Check 1: where a US function calls X, its French twin must call the French X.
    us_names, fr_names = {}, {}
    for s in result:
        for n, a, _ in s["us_functions"]:
            us_names.setdefault(s["us"]["vram"] + a * 4, set()).add(n)
        for n, a, _ in s["functions"]:
            fr_names.setdefault(s["ram"] + a * 4, set()).add(n)
    wrong = {(name, hex(u), hex(f)) for name, u, f in pairs
             if u in us_names and not (us_names[u] & fr_names.get(f, set())) and None not in fr_names.get(f, set())}
    # Check 2: every call lands on a function start.
    lost = {hex(t) for s in result for _, t in calls(s["words"], 0, len(s["words"])) if t not in fr_names}
    lost_us = {hex(t) for s in result for _, t in calls(s["us_words"], 0, len(s["us_words"])) if t not in us_names}

    lines = ["# Generated by tools/port_symbols.py from snap.syms.toml -- do not edit.", ""]
    named = total = 0
    for s in result:
        lines += ["[[section]]", f'name = "{s["name"]}"', f"rom = 0x{s['rom']:X}", f"vram = 0x{s['ram']:08X}",
                  f"size = 0x{s['size']:X}", "functions = ["]
        for n, a, b in s["functions"]:
            total += 1
            named += n is not None
            for n in s["alias"].get(n) or [f"fr_{s['name'][1:]}_{s['ram'] + a * 4:08X}"]:
                lines.append(f'    {{ name = "{n}", vram = 0x{s["ram"] + a * 4:08X}, size = 0x{(b - a) * 4:X} }},')
        lines += ["]", ""]
        unnamed = sum(n is None for n, _, _ in s["functions"])
        if unnamed or len(s["functions"]) != len(s["us_functions"]):
            gone = [n for n, _, _ in s["us_functions"] if n not in {n for n, _, _ in s["functions"]}]
            print(f"{s['name']}: {len(s['us_functions'])} US functions, {len(s['functions'])} French, {unnamed} without a US name; US only: {gone}")
    (ROOT / "recomp/snap.fr.syms.toml").write_text("\n".join(lines), newline="\n")
    print(f"{named}/{total} functions named; .app_render at 0x{app['ram']:08X} ({votes[app['ram']]}/{sum(votes.values())} votes)")
    print(f"{len(pairs)} calls compared, {len(wrong)} disagree: {sorted(wrong)[:8]}")
    print(f"calls to unknown addresses: {len(lost)} French, {len(lost_us)} US: {sorted(lost - lost_us)[:12]}")
    sys.exit(bool(wrong or len(lost) > len(lost_us)))


if __name__ == "__main__":
    main()
