# Bluetooth

Pairs Bluetooth keyboards with a Kindle Paperwhite 4. They then type in Terminal, Notes, Quill, the passcode screen and every text box.

**It needs an Inkwell with connected keyboard support.** Without that a keyboard pairs but types nothing, and Bluetooth is not turned off for sleep.

## Source

- Commit: [stanica/inkwell@f55c4ac](https://github.com/stanica/inkwell/tree/f55c4ac6c478c7c67fb0323c7a4443e9d98f1de1), folder `src/bluetooth`:
  - `bluetooth.c`: the app's screen
  - `bt`: a shell script that downloads, starts, stops and pairs
  - `btchip.c`: starts the Bluetooth chip
  - `uhid/`: a kernel driver, its source and its build script
- Licence: MIT, the same as Inkwell, except `uhid.c`, which is the Linux kernel's own file from Amazon's published source, unchanged, under the GPL, version 2 or later. BlueZ is GPL and LGPL and is not in this entry: it comes from Alpine's `bluez` package, unmodified.

## Build

From a checkout of that commit, on any computer with Docker:

```sh
tools/in-alpine.sh 'QUICK_ONLY=1 tools/fetch.sh && mkdir -p out && tools/kcc -Ithird_party/stb -Isrc/ui -Wno-unused-function -s -fstack-protector-strong -o out/bluetooth src/bluetooth/bluetooth.c && tools/kcc -s -fstack-protector-strong -o out/btchip src/bluetooth/btchip.c'
sha256sum out/bluetooth out/btchip
```

The toolchain is alpine:3.24 with Alpine clang 22.1.3 and musl 1.2.6-r3. Two builds from clean copies gave the same files. They ran in an Alpine 3.24.2 root with the packages `tools/in-alpine.sh` installs, not in Docker.

The driver, on x86-64 Linux with make, clang, bc and perl:

```sh
src/bluetooth/uhid/build.sh /tmp/uhid
```

It downloads Amazon's kernel source and kernel.org's GCC 4.9.4, checks both against their SHA-256, and gives the file below.

| File | SHA-256 |
|---|---|
| `bluetooth` | `a5cec751fc174f8a17619fd2ac7d0860922408ad3dfab62bbe016efde0304491` |
| `bt` | `3b1bc0661f353b23a0091fbb17f3ae731b33f143d14dd08a7bccfe1320eb15e1` |
| `btchip` | `8613214e9ae571cbd6fefe9c859a7bfa89fee1979e137b0427a60b9f3cfe07bd` |
| `uhid-360278.ko` | `631115f6fc70a45c7252d285d3cd7b9ccd56c2aaa6953284cd00ca97744b0215` |

Assets: [release bluetooth-1](https://github.com/stanica/inkwell/releases/tag/bluetooth-1), which also has the driver's source.

## What it installs and uses

- The catalog writes the four files above to `/usr/local/apps/bluetooth/`. Nothing on the drive.
- **It downloads BlueZ itself.** Tapping Download in the app has `apk` install `bluez` and what it depends on into `/usr/local/apps/bluetooth/root`, apart from Inkwell's own packages. `apk` checks them against the Alpine keys Inkwell already has, but their hashes are not in the manifest, and their install scripts run as root inside that folder.
- Home entry: `Bluetooth|keyboard|/usr/local/apps/bluetooth/bluetooth`.
- **The chip.** `btchip` loads Amazon's own firmware for it, from the Kindle's system partition, and hands it to the kernel as `hci0`. It uses none of Amazon's programs. The order of its steps matters: opening the chip's serial port before its clock is on freezes the Kindle until it is restarted by hand.
- **The driver.** BlueZ needs `uhid` for low-energy keyboards, and Amazon's kernel comes without it. `uhid-360278.ko` is for firmware 5.12.4 only, and the kernel refuses to load it anywhere else. It stays loaded until the Kindle restarts. On other firmware the app is meant to fall back to the kernel's own support, for classic keyboards only. That is not tested.
- **Sleep.** Inkwell runs `bt sleep` before a suspend, which turns Bluetooth off, and `bt wake` afterwards, which puts it back if it was on. If it was on, it also starts with the Kindle.
- No network use, apart from the download.

**Removal:** tap Remove download in the app first, which deletes BlueZ and every pairing. `inkwell-apps remove` deletes only the four files.

## Security

- Only paired keyboards can connect (`ClassicBondedOnly`), and the Kindle accepts a new pairing only while you are pairing one in the app.
- The link to a paired keyboard is encrypted. A keyboard that can take a code gets one to type. Many can't, and then nothing proves during pairing that it is the keyboard you meant, so pair where you trust the people around you.
- A paired keyboard types in the Terminal, which is root. Forget a keyboard you no longer have.
- `bt`, BlueZ and D-Bus run as root. BlueZ runs in a chroot, which is not a sandbox.

## Tests

Kindle Paperwhite 4, firmware 5.12.4, Inkwell 1.9.0-beta.9 with the keyboard support and other changes, and one classic Bluetooth 5.1 keyboard:

- Download, turning on and off, searching and pairing in the app.
- Typing in Terminal, Notes and text boxes.
- The keyboard coming back by itself on a key press, after a sleep, after a hibernation and after a restart with Bluetooth on.

`bt` and `uhid-360278.ko` were the same files as here. `bluetooth` and `btchip` were the same source, built with another compiler, and `bluetooth` on a beta.9 tree.

On a computer: `src/test/btchip.sh` runs `btchip` against a pretend chip and checks the order of its steps (9 checks).

**Not tested:**

- This entry on a Kindle: installing, updating and removing it with `inkwell-apps`, and these builds of `bluetooth` and `btchip`.
- A low-energy keyboard, or one that asks for a code.
- Any other firmware, and a PW3, where `boards pw4` keeps it from installing.
- What Bluetooth costs in battery.
- An Inkwell update with it installed.
