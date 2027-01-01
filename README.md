# win98-apps: programs for Windows 98 SE

Small programs for what Windows 98 SE has no screen for. Unofficial: not made
or supported by Microsoft.

| Folder | Program | Needs |
|---|---|---|
| [`camera/`](camera/README.md) | Camera (`CAMERA.EXE`): live picture, pictures and video | any Video for Windows camera |
| [`devscan/`](devscan/README.md) | DevScan (`DEVSCAN.EXE`): every device Windows knows, and what is wrong with it | nothing |
| [`laptop/`](laptop/README.md) | FnKeys (`FNKEYS.EXE`) and Laptop Manager (`LAPMGR.EXE`): Fn keys, processor speed, battery, card drives | `W98KEYS.VXD` and `W98CPU.VXD` from win98-drivers, on the Sony VAIO VPCW11S1E; the Samsung N150 has its own `LAPMGR.EXE` |

The programs build without any driver's source. They use what is installed on
the computer; each folder's README says what that has to be. `common/rt.c` has
the few C runtime pieces they share.

## Build

    ./build.sh

builds every program; the results are in `build/<folder>/`. `./build.sh camera`
builds one. Needs `clang`, `python3` and `mingw-w64` (macOS with Homebrew, or
Ubuntu as in `.github/workflows/build.yml`).

## Licence

MIT: see `LICENSE`.
