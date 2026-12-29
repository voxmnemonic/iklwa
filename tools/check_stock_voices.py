#!/usr/bin/env python3
"""Can anything run the stock instrument's voices? Reads llvm-objdump -d and llvm-nm --print-size of the linked firmware.

  tools/check_stock_voices.py disassembly.txt symbols.txt

Their machine code is left out of the image (tools/assemble_firmware.sh), so a call to one would run into nothing. Goes up from
them through every caller, and there may be only two ways in:
- fm1_engine_render, the stock instrument's way in. Nobody calls it.
- WORKER, on the second core, in a loop from CORE1. It renders when the count of requests in `exchange` is not the
  count it has served. Only ASK, for fm1_engine_render, touches `exchange`, and only WORKER writes its own count: both stay 0."""
import bisect, re, sys

TOP, ASK, WORKER, CORE1 = "fm1_engine_render", "fm1_r_ffe3f82683f6", "fm1_r_e7d3da61dac2", "fm1_r_2c729ca92be9"
SERVED = r"\[r\d+\+360\] = "                  # WORKER's count, in the library's merged variables, which start with adc_scan_busy
VOICES = "render synth_dx7_render bass303_render bass303_bank_render psg_render pluck_render sampledrum_render kit_render PSG_mix sample_at fm1_sea_decode_groups drum808_kit_render drum808_kit_render_st".split()


def main():
    syms = []
    for line in open(sys.argv[2], encoding="utf-8", errors="replace"):
        m = re.match(r"([0-9a-f]{8}) ([0-9a-f]{8}) \S (\S+)", line)
        if m and int(m[2], 16):
            syms.append((int(m[1], 16), int(m[2], 16), m[3]))
    end = {a: a + z for a, z, _ in syms}
    named = {a: n for a, _, n in syms}
    names = {n for _, _, n in syms}
    lost = [v for v in VOICES + [TOP, ASK, WORKER, CORE1, "exchange", "adc_scan_busy"] if v not in names]
    if lost:
        sys.exit(f"not in the firmware: {' '.join(lost)}")
    starts = sorted(end)

    def owner(x):
        i = bisect.bisect_right(starts, x) - 1
        return starts[i] if i >= 0 and x < end[starts[i]] else None

    code = []                                 # address, text
    for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
        m = re.match(r"\s*([0-9a-f]+):\s+(.*)", line)
        if m:
            code.append((int(m[1], 16), m[2]))
    callers, text = {}, {}                    # the start of a function: the functions that go there or hold its address; its code
    for i, (at, ins) in enumerate(code):
        here = owner(at)
        text.setdefault(here, []).append(f"  {at:x}: {ins}")
        to = [int(x, 16) for x in re.findall(r":\s*([0-9a-f]+)\s*>", ins)] + [int(x) for x in re.findall(r"= (\d{8})\b", ins)]
        near = re.search(r"\b(?:call|goto) (-?\d+)\s*$", ins)      # not always spelled out: counted from the next instruction
        if near and i + 1 < len(code):
            to.append(code[i + 1][0] + int(near[1]))
        for f in map(owner, to):
            if f is not None and f != here:
                callers.setdefault(f, set()).add(here)

    def who(f):
        return {named.get(u, "?") for u in callers.get(f, ())}

    seen, todo, bad = set(), [a for a, _, n in syms if n in VOICES], []
    while todo:
        f = todo.pop()
        if f in seen:
            continue
        seen.add(f)
        print(f"  {named[f]} at {f:#x} <- {', '.join(sorted(who(f))) or 'nobody'}")
        if named[f] == CORE1:                 # started with the second core
            continue
        if named[f] == TOP and callers.get(f):
            bad.append(f"{TOP} is called")
        if None in callers.get(f, ()):
            bad.append(f"cannot tell who calls {named[f]}")
        todo += [u for u in callers.get(f, ()) if u is not None]
    one = {n: a for a, _, n in syms}
    if not {one[TOP], one[CORE1]} <= seen:
        bad.append("the voices are not reached the way described above: is this the same library?")
    if who(one["exchange"]) != {ASK, WORKER} or who(one[ASK]) != {TOP}:
        bad.append(f"the second core's requests: exchange <- {who(one['exchange'])}, {ASK} <- {who(one[ASK])}")
    served = {named.get(f, "?") for f in callers.get(one["adc_scan_busy"], ()) if any(re.search(SERVED, x) for x in text[f])}
    if served != {WORKER}:
        bad.append(f"the second core's count is written by {served}")
    if bad:
        for f in sorted(seen | {one[ASK]}):   # the way there, to read
            if end[f] - f < 300:
                print(f"\n{named[f]}:", *text.get(f, []), sep="\n")
        sys.exit("\n".join(bad))
    print(f"nobody calls {TOP}, and the second core is never asked to play: the stock voices can't run")


main()
