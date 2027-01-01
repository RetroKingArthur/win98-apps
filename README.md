# win98-apps: programs for Windows 98 SE <a href="https://buymeacoffee.com/retrokingarthur"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png" alt="Buy Me a Coffee" height="32"></a>

Small programs for what Windows 98 SE has no screen for. Unofficial: not made
or supported by Microsoft.

| Folder | Program | Needs |
|---|---|---|
| [`camera/`](camera/README.md) | Camera (`CAMERA.EXE`): live picture, pictures and video | any Video for Windows camera |
| [`devscan/`](devscan/README.md) | DevScan (`DEVSCAN.EXE`): every device Windows knows, and what is wrong with it | nothing |
| [`laptop/`](laptop/README.md) | FnKeys (`FNKEYS.EXE`) and Laptop Manager (`LAPMGR.EXE`): Fn keys, processor speed, battery, card drives | `W98KEYS.VXD` and `W98CPU.VXD` from win98-drivers, on the Sony VAIO VPCW11S1E; the Samsung N150 has its own `LAPMGR.EXE` |
| [`network/`](network/README.md) | Network Tray (`NETTRAY.EXE`): Wi-Fi networks, passwords, and the cable | `W98NET.VXD` from win98-drivers, and a Wi-Fi driver that knows Windows XP's 802.11 requests, such as `W98ATH.SYS` |
| [`bluetooth/`](bluetooth/README.md) | BtTray (`BTTRAY.EXE`): Bluetooth mice and keyboards. Finds devices; pairing has only passed simulated tests | `W98BT.SYS` from win98-drivers |

The programs build without any driver's source. They use what is installed on
the computer; each folder's README says what that has to be. `common/rt.c` has
the few C runtime pieces they share.

## Build

    ./build.sh

builds every program; the results are in `build/<folder>/`. `./build.sh camera`
builds one.

Releases and GitHub's builds use

    ./docker-build.sh

which does the same in a container with exact compiler versions (GCC 16.2, clang 21)
and needs only Docker. It gives the same files on a Mac, on Linux and on GitHub.
`./build.sh` alone uses the compilers installed here: `clang`, `python3`, `perl`,
`openssl`, `zip` and `mingw-w64`; another compiler version gives other files.

## Licence

MIT: see `LICENSE`.
