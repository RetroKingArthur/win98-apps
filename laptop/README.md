# Laptop programs

| Folder | Program | State |
|---|---|---|
| `fnkeys/` | FnKeys (`FNKEYS.EXE` + `FNHOOK.DLL`): volume, mute and brightness on the Fn keys, with a bar on screen; Fn Lock | works on the Sony VAIO VPCW11S1E |
| `lapmgr/` | Laptop Manager (`LAPMGR.EXE`): processor speed and temperature in the tray, the battery icon, Fn Lock, hiding empty card drives and their letters | works on the VAIO, whose battery has only been seen as "no battery"; the battery icon and its details work on the Samsung N150 |
| `drivers/` | `w98keys_api.h`, `w98cpu_api.h`: how the programs talk to `W98KEYS.VXD` and `W98CPU.VXD` | |
| `machine/` | one file for each laptop model, with its numbers | |
| `tests/` | host tests | |

The drivers are in win98-drivers (`laptop/`). Building the programs does not
need them: `drivers/` and `machine/` are copies of the files there, and a
change to one of these has to be made in both repositories.

## How they work with the drivers

| Program | Uses |
|---|---|
| FnKeys | `W98KEYS.VXD` for the brightness keys and the brightness; Windows itself for volume and mute |
| Laptop Manager | `W98CPU.VXD` for speed and temperature; `W98KEYS.VXD` for the battery; Windows itself for hiding card drives |

A program opens the `.VXD`, which makes Windows load it, and asks it. Why these
are drivers, and why VxDs and not `.SYS`, is in win98-drivers,
`laptop/README.md`.

## Limitations

- **One build for each laptop model.** `W98KEYS.VXD` only passes bytes on, so the
  program has to know what they mean on each laptop.
- **Card drives are found by the name RICOH**, so another maker's reader is not
  hidden.
- **Samsung N150:** no FnKeys.

## Ideas, not done yet

- **One Laptop Manager for every laptop**: it asks the driver what it supports and
  shows only that. This needs `W98KEYS.VXD` version 2, which answers questions
  such as "how full is the battery?".
- **Find card readers by the `CardReader` mark** that the readers' INFs in
  win98-drivers now write, whoever made them.

## Another laptop

The embedded controller's addresses, the hotkey event and its codes, the Fn
keys' scan codes and which F key carries which action, the backlight register
and its levels, and the battery's bytes are all in the machine file. Another
laptop is another machine file, built with `-DMACHINE_FILE='"other.h"'`;
`machine.h` lists what one must define. `tools/check_layers.sh` fails the
build if a machine number appears anywhere else.

## Build

    ./build.sh [outdir]

runs the host tests (Fn keys and levels, processor speed and load, battery)
and builds the programs (default: `build/`), and the Samsung N150's
`LAPMGR.EXE` in `samsung-n150/` below it. Needs `clang` and `mingw-w64`.
