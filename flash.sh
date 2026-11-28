#!/bin/bash
# Write the aesd-bme280-image to an SD card.
# Usage: ./flash.sh /dev/sdX
#
# Safety checks: the target must be a whole, removable USB disk that does
# not hold the running system. Everything on it is erased after a prompt.
set -euo pipefail

cd "$(dirname "$0")"
IMAGE=build/tmp/deploy/images/raspberrypi3/aesd-bme280-image-raspberrypi3.rootfs.wic.bz2
DEV=${1:-}

die() {
	echo "error: $*" >&2
	exit 1
}

[ -n "$DEV" ] || die "usage: $0 /dev/sdX (run lsblk to find the SD card)"
[ -f "$IMAGE" ] || die "image not found: $IMAGE (run ./build.sh first)"
[ -b "$DEV" ] || die "$DEV is not a block device"
[ "$(lsblk -dno TYPE "$DEV")" = "disk" ] || die "$DEV is a partition, pass the whole disk (e.g. /dev/sda)"
[ "$(lsblk -dno RM "$DEV" | tr -d ' ')" = "1" ] || die "$DEV is not removable, refusing to write"
[ "$(lsblk -dno TRAN "$DEV")" = "usb" ] || die "$DEV is not a USB device, refusing to write"

root_src=$(findmnt -no SOURCE /)
root_disk=$(lsblk -no PKNAME "$root_src" 2>/dev/null || true)
[ "/dev/${root_disk}" != "$DEV" ] || die "$DEV holds the running system"

lsblk -o NAME,SIZE,MODEL,LABEL,MOUNTPOINTS "$DEV"
read -r -p "Erase everything on $DEV and write the image? Type yes: " answer
[ "$answer" = "yes" ] || die "aborted"

for part in $(lsblk -lnpo NAME "$DEV" | tail -n +2); do
	if findmnt -rn -S "$part" >/dev/null; then
		udisksctl unmount -b "$part" || sudo umount "$part"
	fi
done

bzcat "$IMAGE" | sudo dd of="$DEV" bs=4M conv=fsync status=progress
sync
echo "Done. Move the card to the Raspberry Pi and power it on."
