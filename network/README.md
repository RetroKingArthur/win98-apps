# Network Tray

`NETTRAY.EXE`: the Wi-Fi program in the Windows 98 tray. It lists networks,
connects (open, WEP, WPA2 Personal), keeps profiles, asks for an IP address
and switches Wi-Fi off while the Ethernet cable is in.

It never touches the card. It speaks the 802.11 requests of Windows XP to
whatever Wi-Fi driver is installed, through `W98NET.VXD` (in win98-drivers,
`network/vxd/`): Windows 98 gives a program no other way to reach a network driver.
The WPA2 handshake (password to keys) runs here, in `src/wpa.c`; the driver
is only handed the keys.

- `src/`: the program. `ui.c` the tray and windows, `wifi.c` scan, connect
  and profiles, `wpa.c` and `crypto.c` the handshake, `eth.c` and `iphlp.c`
  the cable and addresses, `vxdio.c` the way to the helper.
- `drivers/`: `w98net_api.h`, how the program talks to the VxD: a copy of the
  file in win98-drivers (`network/vxd/`), so that this builds without it.
- `tests/`: the ciphers against published vectors, and the handshake against
  a simulated access point.

Nothing here knows a card. The Wi-Fi adapter is the one whose driver answers
Wi-Fi questions; the wired one is a card on a bus (not Dial-Up or a VPN) whose
driver says whether its cable is in. With several wired cards the first that
answers is watched.

**State:** the version before this one worked on the Sony VAIO VPCW11S1E. This
one, with `W98NET.VXD` and the cable asked from the driver, has **not yet run on a
laptop**.

`./build.sh OUT` runs the tests and writes `NETTRAY.EXE`. To see what it does on
the computer, start it as `NETTRAY.EXE /debug /log`: it writes `NETTRAY.LOG`
next to itself.

Setup (win98-setup) installs it.
