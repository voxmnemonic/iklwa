#!/usr/bin/env python3
"""Can anything call the stock instrument's voices? Reads llvm-objdump -d and llvm-nm --print-size of the linked firmware.

  tools/check_stock_voices.py disassembly.txt symbols.txt

Their machine code is left out of the image (tools/assemble_firmware.sh), so a call to one would run into nothing. Goes up from
them through every caller; that must end at fm1_engine_render, which nobody calls."""
import re, sys

TOP = "fm1_engine_render"
VOICES = "render synth_dx7_render bass303_render bass303_bank_render psg_render pluck_render sampledrum_render kit_render PSG_mix sample_at fm1_sea_decode_groups drum808_kit_render drum808_kit_render_st".split()


def main():
    syms = []
    for line in open(sys.argv[2], encoding="utf-8", errors="replace"):
        m = re.match(r"([0-9a-f]{8}) ([0-9a-f]{8}) \S (\S+)", line)
        if m and int(m[2], 16):
            syms.append((int(m[1], 16), int(m[2], 16), m[3]))
    at = {}                                   # a name can be there twice
    for a, _, n in syms:
        at.setdefault(n, set()).add(a)
    end = {a: a + z for a, z, _ in syms}
    named = {a: n for a, _, n in syms}
    lost = [v for v in VOICES + [TOP] if v not in at]
    if lost:
        sys.exit(f"not in the firmware: {' '.join(lost)}")
    code = open(sys.argv[1], encoding="utf-8", errors="replace").read()
    callers = {}                              # the start of a function -> the functions that go there or hold its address
    starts = sorted(end)
    import bisect
    def owner(x):
        i = bisect.bisect_right(starts, x) - 1
        return starts[i] if i >= 0 and x < end[starts[i]] else None
    here, text = None, {}
    for line in code.splitlines():
        ins = re.match(r"\s*([0-9a-f]+):\s", line)
        if ins:
            here = owner(int(ins[1], 16))
            text.setdefault(here, []).append(line)
        for t in [int(x, 16) for x in re.findall(r":\s*([0-9a-f]+)\s*>", line)] + [int(x) for x in re.findall(r"= (\d{8})\b", line)]:
            to = owner(t)
            if to is not None and to != here:
                callers.setdefault(to, set()).add(here)
    seen, todo, ways = set(), [a for v in VOICES for a in at[v]], []
    while todo:
        f = todo.pop()
        if f in seen:
            continue
        seen.add(f)
        up = callers.get(f, set())
        ways.append(f"  {named[f]} at {f:#x} <- {', '.join(sorted(named.get(u, '?') for u in up)) or 'nobody'}")
        todo += [u for u in up if u is not None]
    print("\n".join(sorted(ways)))
    tops = {named[f] for f in seen if not callers.get(f)}
    print("nobody calls:", " ".join(sorted(tops)))
    if tops != {TOP} or None in seen or any(None in callers.get(f, ()) for f in seen):
        for f in sorted(seen | at[TOP]):              # the way there, to read
            if end[f] - f < 300:
                print(f"\n{named[f]}:", *text.get(f, []), sep="\n")
        for line in text.get(None, []):
            if any(f"{f:x} >" in line or str(f) in line for f in seen):
                print("outside any function:", line)
        sys.exit(f"something other than {TOP} reaches the voices")


main()
