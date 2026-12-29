#!/bin/sh
# Builds the SD card image, build/FM1-stage-mirror.img.xz, on Linux:
#   apt install gcc-aarch64-linux-gnu qemu-user-static busybox dosfstools mtools fdisk kmod xz-utils git curl
#   pi-mirror/build.sh
# The kernel and its drivers are Raspberry Pi's own, at a pinned commit; busybox is Ubuntu's.
set -eu
cd "$(dirname "$0")"
FW=12eeaa12865869b07db760f4bbb7507ec6f1976c          # raspberrypi/firmware, stable, 2026-06-01
VERS='6.18.33-v8-16k+ 6.18.33-v8+'                      # the kernels of a Pi 5 and a Pi 3
BB_URL=http://ports.ubuntu.com/ubuntu-ports/pool/main/b/busybox/busybox-static_1.36.1-6ubuntu3.1_arm64.deb
BB_SHA=d96535e0402c011e0ee43449799df2f4504d44b842e4f2b3a6cbc845508eaafc
B=$PWD/build; mkdir -p "$B"

if [ ! -f "$B/fw/modules/6.18.33-v8+/kernel/fs/exfat/exfat.ko.xz" ]; then
  rm -rf "$B/fw"; git init -q "$B/fw"
  git -C "$B/fw" config gc.auto 0
  git -C "$B/fw" remote add origin https://github.com/raspberrypi/firmware.git
  git -C "$B/fw" fetch -q --depth 1 --filter=blob:none origin $FW
  git -C "$B/fw" ls-tree -r --name-only $FW $(for v in $VERS; do echo "modules/$v"; done) | grep -E "/(modules\.(builtin|order|builtin\.modinfo)|kernel/(drivers/(gpu/drm/([^/]*|vc4/.*|display/.*|clients/.*)|i2c/.*|hid/.*|hwmon/.*|media/(cec|mc)/.*|video/backlight/.*|input/keyboard/gpio_keys.*|staging/vc04_services/bcm2835-audio/.*)|fs/exfat/.*|sound/(core|usb)/.*|sound/soc/(snd-soc-core.*|codecs/snd-soc-hdmi-codec.*)))$" > "$B/list"
  printf '%s\n' boot/kernel_2712.img boot/bcm2712-rpi-5-b.dtb boot/bcm2712d0-rpi-5-b.dtb boot/overlays/overlay_map.dtb \
    boot/bootcode.bin boot/start.elf boot/fixup.dat boot/kernel8.img boot/bcm2710-rpi-3-b.dtb boot/bcm2710-rpi-3-b-plus.dtb \
    boot/overlays/vc4-kms-v3d.dtbo boot/overlays/vc4-kms-v3d-pi5.dtbo boot/overlays/bcm2712d0.dtbo boot/LICENCE.broadcom boot/COPYING.linux >> "$B/list"
  git -C "$B/fw" checkout -q $FW --pathspec-from-file="$B/list"
fi
if [ ! -f "$B/busybox" ]; then
  curl -fsS -o "$B/bb.deb" "$BB_URL"; echo "$BB_SHA  $B/bb.deb" | sha256sum -c --quiet
  dpkg-deb --fsys-tarfile "$B/bb.deb" | tar -xO ./usr/bin/busybox > "$B/busybox"
fi

aarch64-linux-gnu-gcc -static -O3 -mcpu=cortex-a53 -ffast-math -Wall -Wextra -Werror -s -o "$B/mirror" mirror.c ../ui/vs_gfx.c -lm -pthread

R=$B/root; rm -rf "$R"; mkdir -p "$R/bin" "$R/dev" "$R/lib/modules"
cp init "$R/init"; cp "$B/busybox" "$B/mirror" save-log save-settings "$R/bin/"; chmod 755 "$R/init" "$R"/bin/*
for v in $VERS; do
  cp -r "$B/fw/modules/$v" "$R/lib/modules/"
  find "$R/lib/modules/$v" -name '*.ko.xz' -exec xz -d {} +
  sed -i 's/\.ko\.xz$/.ko/' "$R/lib/modules/$v/modules.order"
  depmod -b "$R" "$v"
  for m in vc4 snd-usb-audio i2c-brcmstb i2c-bcm2835 snd-soc-hdmi-codec snd-bcm2835 exfat; do     # each driver and all it needs is there
    modprobe -d "$R" -S "$v" --show-depends $m > /dev/null
  done
done
(cd "$R" && find . | LC_ALL=C sort | cpio -o -H newc --quiet -R 0:0 | gzip -9n) > "$B/initramfs.gz"

IMG=$B/FM1-stage-mirror.img; MB=128
rm -f "$IMG" "$IMG.xz"; truncate -s ${MB}M "$IMG"
printf 'label: dos\nlabel-id: 0x464d3121\nstart=2048, type=c, bootable\n' | sfdisk -q "$IMG"
mkfs.vfat -F 32 -n FM1MIRROR -i 464D3121 --offset 2048 "$IMG" $(((MB * 2048 - 2048) / 2)) > /dev/null
P="$IMG@@1M"
qemu-aarch64-static "$B/mirror" --defaults > "$B/mirror-settings.txt"
head -c 65536 /dev/zero | tr '\0' '\n' > "$B/mirror-log.txt"
mcopy -i "$P" card/config.txt card/cmdline.txt "$B/mirror-settings.txt" "$B/mirror-log.txt" "$B/initramfs.gz" "$B"/fw/boot/*.img \
  "$B"/fw/boot/*.dtb "$B/fw/boot/bootcode.bin" "$B/fw/boot/start.elf" "$B/fw/boot/fixup.dat" "$B/fw/boot/LICENCE.broadcom" "$B/fw/boot/COPYING.linux" ::
mmd -i "$P" ::overlays; mcopy -i "$P" "$B"/fw/boot/overlays/* ::overlays
xz -T0 -k "$IMG"
mdir -i "$P" ::; ls -l "$B/initramfs.gz" "$IMG.xz"; (cd "$B" && sha256sum FM1-stage-mirror.img.xz)
