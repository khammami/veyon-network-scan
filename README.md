# Network scan for Veyon

[![build](https://github.com/khammami/veyon-network-scan/actions/workflows/build.yml/badge.svg)](https://github.com/khammami/veyon-network-scan/actions/workflows/build.yml)

An add-on for [Veyon](https://veyon.io) Master that fills the computer list by itself. It scans your
network for computers running Veyon, asks each one for its computer name and files it in a room by
that name: `LAB2-PC08` goes in room `LAB2`, a name without `-` goes in `Other computers`. While
Master is open it keeps scanning, so new PCs appear and a changed IP address is followed. Nothing
extra is installed on the lab PCs.

It is meant for labs where the PCs get their address by DHCP and have no usable DNS names.

![Veyon Master with three rooms and ten computers listed by the scan](docs/veyon-master.png)

*Veyon Master with the list filled by the scan. These are simulated PCs with drawn test screens;
LAB2-PC04 has been switched off.*

## Requirements

- Teacher PC: Ubuntu 24.04 (amd64) with the `veyon` package from the
  [Veyon releases](https://github.com/veyon/veyon/releases), version 4.11.4 or 4.11.7.
- Veyon set up with **key file authentication**, with your public key on the lab PCs.
- Lab PCs: Veyon 4.8 or newer, so that they report their name.

## Install on the teacher PC

1. Check your Veyon version: `dpkg -l veyon`
2. Download the `.deb` made for that version from
   [Releases](https://github.com/khammami/veyon-network-scan/releases), or [build it](#build).
3. `sudo apt install ./veyon-network-scan_*.deb`
4. By default the teacher PC's own subnet is scanned. For other ranges:
   `sudo veyon-cli config set NetworkScan/Subnets "192.168.1.0/24 192.168.2.10-40"`
5. With some lab PCs switched on, run `veyon-cli networkscan scan`. It lists them by name.
6. `sudo veyon-cli networkscan enable`, restart Veyon Master and tick your rooms once.

## Daily use

- A switched-off PC stays in the list as offline. Veyon's *Power on* sends it a Wake-on-LAN
  packet, which works only if the PC's BIOS allows it.
- See what is known: `veyon-cli networkscan list`
- Remove a PC that is gone: `veyon-cli networkscan forget LAB2-PC08` (or `forget all`).
  A PC not seen for 90 days is dropped by itself.

## Settings

In Veyon Configurator, page **Network scan**: address ranges, room for other computer names and
*Scan now*. How often Master scans: page **General**, *Network object directory*, update interval
(default 60 s).

![The Network scan page of Veyon Configurator after a test scan](docs/configurator-network-scan.png)

## Security

Veyon's key login proves to a PC who you are, but does not check who that PC is. Master tries to
log in to everything that answers on Veyon's port in the scanned ranges, so a rogue device there
could abuse that to take control of your lab PCs.

- Scan only the ranges where your PCs are, on networks you are responsible for.
- If other people's devices can join those networks, restrict the **Veyon Server** inbound rule in
  Windows Firewall on the lab PCs to the teacher PC's IP address (Scope tab, remote addresses).
  The teacher PC then needs a fixed address. This step is not tested.

## Undo

`sudo veyon-cli networkscan disable` brings back your previous computer list, unchanged.
`sudo apt remove veyon-network-scan` uninstalls the add-on.

## After a Veyon upgrade

The add-on fits exactly one Veyon version, so `apt` asks to remove it when you upgrade Veyon.
Install the `.deb` made for the new version from Releases, or build it yourself, then run
`sudo veyon-cli networkscan enable` again.

## Build

On an Ubuntu 24.04 computer with the `veyon` package installed:

```sh
./build.sh
```

It installs the build tools it needs, downloads the sources of your Veyon version (for their
headers) and writes the `.deb` next to the script.

The [workflow](.github/workflows/build.yml) does the same for each Veyon version listed in it, then
runs [tests/smoke.sh](tests/smoke.sh): a real Veyon Server on a second network address has to be
found and named.

- **New Veyon version:** add it, with the SHA-256 of its package, to the list in the workflow.
- **New release:** set the version in `CMakeLists.txt`, then publish a release on GitHub (or push a
  tag) with the matching name, such as `v1.1`. The workflow attaches the `.deb` files to it.

## If something is wrong

| What you see | Cause |
|---|---|
| The scan finds nothing | Wrong range, or the PCs are off |
| `refused our authentication key` | That PC does not have your public key |
| A PC listed by its IP address | Its Veyon is older than 4.8 and reports no name |
| Two tiles `NAME (xx:yy)` | Two PCs share one computer name; rename one |

## How far it is tested

Only in simulations on Ubuntu 24.04: virtual PCs, each with its own network address and a real
Veyon Server, watched from a real Veyon Master.

- Veyon 4.11.4, with 16 PCs: changed and swapped addresses, new and switched-off PCs, a wrong key,
  two PCs with one name, and 125 random on/off/address changes under a memory checker.
- Veyon 4.11.7, with 7 PCs: rooms and screens, a changed address, a switched-off and a new PC.

**Not tested yet: real Windows PCs, a real network, Deep Freeze.** Reports are welcome.

Not affiliated with the Veyon project. Licence: [GPL-2.0-or-later](LICENSE), like Veyon.
