#!/bin/sh
# Assemble a buildable FM-1 firmware tree: M-VAVE's fm1_open (pinned) with the
# engine, UI and device glue of this firmware dropped in.
#
#   tools/assemble_firmware.sh [output-dir]
#   tools/assemble_firmware.sh --sources output-dir    only our sources, into a tree made before
#
# Then build that tree with M-VAVE's documented toolchain (Windows, JieLi
# 2.5.3): sdk/Build.ps1 -FirmwareOnly -Toolchain C:\JL\pi32
# or let CI do it (docs/BUILDING.md).
set -eu
HERE=$(cd "$(dirname "$0")/.." && pwd)
ONLY=; if [ "${1:-}" = --sources ]; then ONLY=1; shift; fi
OUT=${1:-"$HERE/build/fm1-synth"}
FM1_OPEN_URL=https://github.com/m-vave/fm1_open.git
FM1_OPEN_COMMIT=b108106635303cba1303393f4bb7e387c41e5ded   # V14 as of 2026-12-21
# python3 on Linux/macOS; plain "python" on Windows runners
PY=${PYTHON:-$(command -v python3 || command -v python)}
GIT_CLONE_FLAGS="-c core.autocrlf=false"

# 1. Our own sources: engine and UI (shared with the host tests and the browser
# build), and the device glue, which replaces the stock screen
sources() {
  mkdir -p "$OUT/app/velvet"
  cp "$HERE"/engine/vs_engine.c "$HERE"/engine/vs_engine.h "$HERE"/ui/vs_gfx.c "$HERE"/ui/vs_gfx.h "$HERE"/ui/vs_ui.h \
     "$HERE"/ui/vs_draw.h "$HERE"/firmware/vs_midi.h "$OUT/app/velvet/"
  # The panel UI runs only in the control loop, so it is compiled inside
  # app/screen.c, the unit Build.ps1 builds with -Oz (size) instead of -O2.
  # A non-.c name keeps Build.ps1 from also compiling it on its own.
  sed 's|#include "../engine/vs_engine.h"|#include "vs_engine.h"|' "$HERE/ui/vs_ui.c" > "$OUT/app/velvet/vs_ui_unit.h"
  { cat "$HERE/firmware/screen.c"
    printf '\n/* Panel UI, compiled here for -Oz (see assemble_firmware.sh) */\n#include "velvet/vs_ui_unit.h"\n'; } > "$OUT/app/screen.c"
}
if [ -n "$ONLY" ]; then sources; exit; fi

rm -rf "$OUT"
git $GIT_CLONE_FLAGS clone --quiet "$FM1_OPEN_URL" "$OUT"
git -C "$OUT" checkout --quiet "$FM1_OPEN_COMMIT"

sources

# 2. The stock files that need a change
# Audio: render the synth instead of the stock instrument
"$PY" - "$OUT" "$HERE/VERSION" <<'PY'
import sys, pathlib
root = pathlib.Path(sys.argv[1])

def patch(rel, pairs):
    p = root / rel
    s = p.read_text(encoding='utf-8')
    for old, new in pairs:
        if old not in s:
            sys.exit(f"patch failed: {rel}: {old!r} not found (fm1_open changed?)")
        s = s.replace(old, new, 1)
    p.write_text(s, encoding='utf-8', newline='')

patch("app/board/audio.c", [
    ('#include "audio_output.h"\n', '#include "audio_output.h"\n#include "velvet/vs_engine.h"\n'),
    ("    /* The library renders the instrument; APP mixes external audio. */\n"
     "    if (fm1_engine_render(rendered, FM1_BLOCK_FRAMES) != 0) {\n"
     "        ++statistics.overruns;\n"
     "        return;\n"
     "    }\n",
     "    /* the synth renders the instrument; APP mixes external audio.\n"
     "     * Nothing calls fm1_engine_render, so the stock voices never run (see the\n"
     "     * linker script in assemble_firmware.sh). */\n"
     "    vs_render(rendered, FM1_BLOCK_FRAMES);\n"),
    # A block 7/8 of its time in the making was thrown away, a click, with 0.36 ms still to go. Copying it takes
    # a few hundredths of that, and whether it came in time is checked after the copy as well.
    ("elapsed(start, FM1_AUDIO_TIMER_COUNT) < block_ticks - (block_ticks >> 3)) {",
     "elapsed(start, FM1_AUDIO_TIMER_COUNT) < block_ticks - (block_ticks >> 5)) {"),
])
patch("app/midi_router.c", [
    ("void fm1_app_midi_received(unsigned source, const uint8_t *m, size_t n)\n{",
     "void vs_device_midi(const uint8_t *m, size_t n);\n"
     "void fm1_app_midi_received(unsigned source, const uint8_t *m, size_t n)\n{"),
    ("    (void)fm1_midi_post(m, n);\n", "    vs_device_midi(m, n);\n"),
])
# M-VAVE's project editor (SysEx commands 1-10 and DX7 voice dumps) edits the
# stock instrument, which never plays here. Refusing them drops about 4 KB.
# The sample bank goes too: our saves are in its place, and an upload would
# erase them. Kept: status, MMC, and the update protocol (the SDK's own).
patch("app/samples.c", [
    ("    unbind();\n    state = total = position = 0;\n    checksum = ~0U;\n    state = 1;\n", "    state = 0;   /* no bank */\n"),
    ("    if (state == 3 && fm1_millis() - changed_at > 10000U)\n", "    return;\n    if (state == 3 && fm1_millis() - changed_at > 10000U)\n"),
])
patch("app/transfer.c", [
    ("    if (cmd == 12 && n == 4) return groove", "    if (cmd >= 12 && cmd <= 16) return r;   /* no sample bank */\n    if (cmd == 12 && n == 4) return groove"),
    ("    if (cmd == 1 && n == 2) {\n", "    if (cmd) return r;   /* no stock projects */\n    if (cmd == 1 && n == 2) {\n"),
    ("    if (message[1] == 0x43) {\n", "    if (message[1] == 0x43) goto discard;   /* no DX7 voices */\n    if (0) {\n"),
])
# The stock groovebox's own projects would load at every boot into an engine that
# never plays. Without that, its storage code (about 6 KB of flash) drops out.
# Kept: the saved radio settings, which Bluetooth MIDI uses.
p = root / "app/project.c"
s = p.read_text(encoding="utf-8")
head, poll = s[:s.index("void groove_project_poll(void)")], s[s.index("void groove_project_poll(void)"):]
marks = ["    if (session_pending == 2) {\n", "    if (role_pending == 2) {\n", "    if (settings_dirty && "]
if any(poll.count(m) != 1 for m in marks): sys.exit("patch failed: project.c: groove_project_poll (fm1_open changed?)")
a, b, c = (poll.index(m) for m in marks)
p.write_text(head + poll[:a] + "    restore_pending = 0;   /* no stock projects */\n" + poll[b:c] + "}\n", encoding="utf-8", newline="")
# Build.ps1 insists on that code, and the SDK's manifest on Build.ps1.
import hashlib
ps, mf = root / "sdk/Build.ps1", root / "sdk/manifest.json"
old = hashlib.sha256(ps.read_bytes()).hexdigest()
patch("sdk/Build.ps1", [("'groove_tuning_capture','groove_tuning_apply','groove_project_apply_edit')", "'groove_tuning_capture')")])
patch("sdk/manifest.json", [(old, hashlib.sha256(ps.read_bytes()).hexdigest())])
# The stock instrument's voices sit in the prebuilt library, which stays as it is. Nothing calls
# fm1_engine_render, the way to them, but the linker can't tell: it shares a section with code that does run. So their machine
# code is left out of the image. They keep their place in RAM (Build.ps1 checks it), with nothing in it: about 14 KB of flash.
# tools/check_stock_voices.py proves on the linked firmware that nothing can run them.
import struct
VOICES = """render kit_render drum808_kit_render drum808_kit_render_st synth_dx7_render bass303_render bass303_bank_render
    PSG_mix psg_render pluck_render sampledrum_render sample_at sea_decode_groups""".split()
def sections(lib):             # the names of its .volatile_ram_code sections; the library is an archive of one ELF file
    b = lib.read_bytes(); b = b[b.index(b"\x7fELF"):]
    at, (size, count, names) = struct.unpack_from("<I", b, 32)[0], struct.unpack_from("<HHH", b, 46)
    text = struct.unpack_from("<I", b, at + names * size + 16)[0]
    starts = [text + struct.unpack_from("<I", b, at + i * size)[0] for i in range(count)]
    return [n for n in (b[s:b.index(b"\0", s)].decode() for s in starts) if n.startswith(".volatile_ram_code")]
have = sections(root / "sdk/lib/libfm1_engine.a")
out = [".volatile_ram_code.fm1_" + v for v in VOICES]
if len(set(have)) != len(have) or not set(out) <= set(have): sys.exit("patch failed: the stock voices' sections (fm1_open changed?)")
ld, line = root / "sdk/config/linker.ld.in", "        *(.volatile_ram_code .volatile_ram_code.*)\n"
old = hashlib.sha256(ld.read_bytes()).hexdigest()
patch("sdk/config/linker.ld.in", [
    (line, "        *(EXCLUDE_FILE(*startup.S.o*) .volatile_ram_code EXCLUDE_FILE(*startup.S.o*) .volatile_ram_code.*)\n"
           "        *startup.S.o*(" + " ".join(n for n in have if n not in out) + ")\n"),
    ("        *(.mem_heap)\n", "        *(.mem_heap)\n        . = ALIGN(4);\n        *startup.S.o*(" + " ".join(out) + ")   /* never run, not in flash */\n")])
patch("sdk/manifest.json", [(old, hashlib.sha256(ld.read_bytes()).hexdigest())])
# Version and update identity, both from the VERSION file (X.Y.Z):
#   FM1_RELEASE_VERSION  "V" + X Y Z      0.1.0 -> V10   (Build.ps1 accepts V01..V999)
#   FM1_UPDATE_PRODUCT   FM-1_85XYYZZ     0.1.0 -> FM-1_8500100
# Build.ps1 only accepts FM-1_8 + six digits. M-VAVE's own open builds use
# FM-1_80000NN (V14 = FM-1_8000014) and several community firmwares FM-1_8XXYYZZ
# (FM-1_801....), CUdGEL the "4" band, and this one "5": installers can then tell it apart
# from stock and see which version is on the FM-1. See docs/BUILDING.md.
import re
ver = pathlib.Path(sys.argv[2]).read_text(encoding='utf-8').strip()
m = re.fullmatch(r"(\d)\.(\d)\.(\d)", ver)
if not m:
    sys.exit(f"VERSION must be X.Y.Z with single digits (V{{XYZ}} must fit V01..V999), got {ver!r}")
x, y, z = (int(g) for g in m.groups())
release = f"V{x}{y}{z}" if x else f"V{y}{z}"   # Build.ps1 takes no leading zero before three digits
product = f"FM-1_85{x}{y:02d}{z:02d}"
patch("app/version.h", [
    ('#define FM1_RELEASE_VERSION "V14"', f'#define FM1_RELEASE_VERSION "{release}"'),
    ('#define FM1_UPDATE_PRODUCT "FM-1_8000014"', f'#define FM1_UPDATE_PRODUCT "{product}"\n#define VS_FW_VERSION "{ver}"   /* the boot screen shows it */'),
])
print(f"version {ver}: {release}, update identity {product}")
print("patched audio.c, midi_router.c, version.h")
PY

# 3. The stock DX7 factory bank (128 voices, ~10 KB of flash and a 16 KB RAM
# copy) is never played, since the synth renders the audio. None of it goes in:
# one blank voice of our own (128 zeros) answers for every program.
"$PY" - "$OUT" <<'PY'
import sys, pathlib
root = pathlib.Path(sys.argv[1]) / "app"
(root / "fm_factory.inc").write_text(
    "/* One blank voice, no factory data (see assemble_firmware.sh). */\n"
    "/* packed: a 0, then 127 more copied from one byte back */\n"
    "static const uint8_t factory_packed[] = { 0, 252, 1 };\n", encoding="utf-8")
c = (root / "fm_factory.c").read_text(encoding="utf-8")
for old, new in [("static uint8_t factory_raw[FM1_FM_PROGRAMS*128];", "static uint8_t factory_raw[128];"),
                 ("return factory_raw+(program%FM1_FM_PROGRAMS)*128;", "(void)program; return factory_raw;")]:
    if old not in c: sys.exit(f"patch failed: fm_factory.c: {old!r}")
    c = c.replace(old, new, 1)
(root / "fm_factory.c").write_text(c, encoding="utf-8", newline="")
print("factory bank replaced by one blank voice")
PY

echo "assembled: $OUT"
