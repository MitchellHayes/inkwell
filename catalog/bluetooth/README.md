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
```

The toolchain is alpine:3.24 with clang 22.1.3 and musl 1.2.6-r3. The driver comes from `src/bluetooth/uhid/build.sh /tmp/uhid`, on x86-64 Linux with make, clang, bc and perl. Both builds give the files in the manifest, which has every hash.

Assets: [release bluetooth-1](https://github.com/stanica/inkwell/releases/tag/bluetooth-1), with the driver's source.

## What it installs and uses

- Four files in `/usr/local/apps/bluetooth/` and the home entry. Nothing on the drive.
- **BlueZ**, which `apk` downloads from Alpine's signed packages into the app's folder when you tap Download. Their install scripts run as root inside that folder.
- **The Bluetooth chip,** with Amazon's own firmware from the system partition. Opening its serial port before its clock is on freezes the Kindle until it is restarted by hand; `btchip` takes care of the order.
- **A kernel driver,** `uhid`, only on firmware 5.12.4. Low-energy keyboards need it. It stays loaded until the Kindle restarts.
- **Sleep:** Bluetooth turns off before a suspend and comes back afterwards. If it was on, it also starts with the Kindle.

**Removal:** tap Remove download in the app first, which deletes BlueZ and every pairing. `inkwell-apps remove` deletes only the app's own files.

## Security

- Only paired keyboards can connect, and pairing is only possible from the app.
- The link is encrypted. A keyboard that can take a code gets one to type. With others nothing proves it is the keyboard you meant, so pair where you trust the people around you.
- A paired keyboard types in the Terminal, which is root. Forget a keyboard you no longer have.
- BlueZ and D-Bus run as root, in a chroot.

## Tests

Kindle Paperwhite 4, firmware 5.12.4, Inkwell 1.9.0-beta.9 with the keyboard support, and one classic Bluetooth keyboard.

- **This release's files,** copied in by hand: starting with the Kindle, turning off and on, typing in Terminal, Notes and Quill, and reconnecting after a suspend.
- **An earlier build of the same source:** downloading BlueZ, pairing, and reconnecting after a hibernation.

**Not tested:** installing from the catalog on a Kindle, a full beta.11 image, low-energy keyboards, keyboards that ask for a code, any other firmware, battery use, and an Inkwell update with it installed.
