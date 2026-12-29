# The stage mirror

An SD card for a Raspberry Pi 5 or a Pi 3 (B or B+) that puts the FM-1s' screens on a TV. It shows one FM-1 at a time and changes over at random moments.
IKLwA has the mirror in it from the version after v1.2.0. CUdGEL needs a test build (branch `claude/project-thread-quysry` there).

## Use it

1. Write `FM1-stage-mirror.img.xz` to an SD card with Raspberry Pi Imager: *Choose OS > Use custom*. Say no to customising.
2. Connect the converter to HDMI (on a Pi 5, the port **next to the USB-C socket**) and the FM-1s to the Pi's USB ports. Power on last.

There is no shutting down: just pull the plug. The system runs from memory. The card is written only when S is pressed, and
three times per start (25 seconds, 3 and 10 minutes) for `mirror-log.txt`, in place.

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
| N | The FM-1s' sound on the TV: on or off |
| R | Start the next recording |
| A | 4:3 or 16:9 TV |
| S | Save all of this to the card |

If the TV stays black, set `output = 720p`, then `1080p`. `mirror-log.txt` says what the Pi found.

## Sound

The FM-1s send their sound over the same USB cables as the picture: stereo, after the volume knob, so a knob at zero is silence.
The Pi plays both together, in stereo, on every output it has:

- **HDMI**, if the converter or TV takes sound. N, or `sound_tv = off`, silences it, for talking beside the TV.
- **A Pi 3's headphone jack.** A Pi 5 has none.
- **A USB sound adapter**, on either Pi.

All of this starts by itself, with no keyboard. Each output plays a soft low note when it starts: if you hear that but not the
FM-1s, the output works and their sound isn't arriving. For playing live, use a USB sound adapter: about
10 ms behind the FM-1s, plus the adapter's own few. HDMI is about 20 ms and what the TV adds, a Pi 3's headphone jack 50 to 60. (These are
calculated.) `jack_ms = 40` makes the jack quicker, if it doesn't crackle; it goes up by itself when the jack runs empty.

To silence an FM-1's own speaker, put a plug in its headphone jack (headphones, or a bare 3.5 mm plug or adapter) and leave the
volume knob up. Its sound still goes to the Pi.

Put a **USB stick** (FAT32 or exFAT) in the Pi and it records by itself, about 3 seconds after the FM-1s are there. The TV says RECORDING.
Each FM-1 gets a file of its own, `FM1-recordings/take-001-CUdGEL.wav` and `take-001-IKLwA.wav`: 48 kHz, 24 bits, the same start
and in step to the end, so a video editor can line them up as one. Pull the stick or the plug at any time; that costs the last
2 seconds or so. A new take starts with every power-up, when another FM-1 is plugged in, and with R. An hour is about 1 GB for each FM-1.

`sound = off` turns all of this off, in case an FM-1 doesn't like it.

## MIDI between the boxes

With CUdGEL and IKLwA both plugged in, the Pi passes CUdGEL's clock, start and stop, patterns, hits and held effects on to IKLwA, so
they need no Bluetooth. Every second it tells CUdGEL that IKLwA is there (CC 110 on channel 10, value 1; value 0 when it goes).
CUdGEL needs a build that answers to that. `midi_link = off` in the settings turns it off.

## How it works

`build.sh` puts Raspberry Pi's kernel and drivers (pinned), busybox and one program, `mirror.c`, on a FAT card. `init` starts it.
`mirror.c` reads the FM-1s as USB MIDI devices, asks each for its screen every second, and draws straight to HDMI
(`picture.h`: the mood and the glitches). The MIDI has its own thread, ahead of the sound (`sound.h`) and the drawing.
`test/usb_fm1.py` is a pretend FM-1 for QEMU's `usb-redir` device, for trying this without a Pi.

The kernel is GPL-2.0, from [raspberrypi/linux](https://github.com/raspberrypi/linux); the commit is in `extra/git_hash` of the
pinned [raspberrypi/firmware](https://github.com/raspberrypi/firmware) commit. busybox is GPL-2.0, from Ubuntu's source package.
