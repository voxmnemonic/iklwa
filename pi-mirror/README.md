# The stage mirror

An SD card for a Raspberry Pi 5 or a Pi 3 (B or B+) that puts the FM-1s' screens on a TV. It shows one FM-1 at a time and changes over at random moments.
Both need a build with the mirror in it (branch `claude/project-thread-quysry` here and in CUdGEL).

## Use it

1. Write `FM1-stage-mirror.img.xz` to an SD card with Raspberry Pi Imager: *Choose OS > Use custom*. Say no to customising.
2. Connect the converter to HDMI (on a Pi 5, the port **next to the USB-C socket**) and the FM-1s to the Pi's USB ports. Power on last.

There is no shutting down: just pull the plug. The system runs from memory. The card is written only when S is pressed, and
once per start for `mirror-log.txt`, in place.

The settings are in `mirror-settings.txt` on the card, which opens on any computer. A USB keyboard changes them live:

| Key | |
|---|---|
| Space, Enter, Page Up/Down (so a page turner too) | Change over now |
| 1, 2, 0 | Hold CUdGEL, hold IKLwA, back to random |
| C | Color: red, bright, white |
| - and +, arrows | Size and position |
| T | A frame, to fit the picture to the TV |
| M | Mood: off, low, high (embers, smoke, afterglow, dark corners) |
| G | Glitches on or off |
| A | 4:3 or 16:9 TV |
| S | Save all of this to the card |

If the TV stays black, set `output = 720p`, then `1080p`. `mirror-log.txt` says what the Pi found.

## MIDI between the boxes

With CUdGEL and IKLwA both plugged in, the Pi passes CUdGEL's clock, start and stop, patterns, hits and held effects on to IKLwA, so
they need no Bluetooth. Every second it tells CUdGEL that IKLwA is there (CC 110 on channel 10, value 1; value 0 when it goes).
CUdGEL needs a build that answers to that. `midi_link = off` in the settings turns it off.

## How it works

`build.sh` puts Raspberry Pi's kernel and drivers (pinned), busybox and one program, `mirror.c`, on a FAT card. `init` starts it.
`mirror.c` reads the FM-1s as USB MIDI devices, asks each for its screen every second, and draws straight to HDMI
(`picture.h`: the mood and the glitches). The MIDI has its own thread, ahead of the drawing.
`test/usb_fm1.py` is a pretend FM-1 for QEMU's `usb-redir` device, for trying this without a Pi.

The kernel is GPL-2.0, from [raspberrypi/linux](https://github.com/raspberrypi/linux); the commit is in `extra/git_hash` of the
pinned [raspberrypi/firmware](https://github.com/raspberrypi/firmware) commit. busybox is GPL-2.0, from Ubuntu's source package.
