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

- Teacher PC: Ubuntu 24.04 or 26.04 (amd64), or Windows 10 or 11 (64-bit), with Veyon 4.11.4 or
  4.11.7 from the [Veyon releases](https://github.com/veyon/veyon/releases).
- Veyon set up with **key file authentication**, with your public key on the lab PCs.
- Lab PCs: Veyon 4.8 or newer, so that they report their name.

## Install on the teacher PC

Take the file made for your Veyon version from
[Releases](https://github.com/khammami/veyon-network-scan/releases), or [build it](#build).
Release 1.0 has files for Ubuntu 24.04 only.

**Ubuntu**

1. Check your Veyon version: `dpkg -l veyon`
2. Download the `.deb` for that version and your Ubuntu release.
3. `sudo apt install ./veyon-network-scan_*.deb`

**Windows**

1. Check your Veyon version in a Command Prompt: `"C:\Program Files\Veyon\veyon-cli" --version`
2. Download the `windows-x64.zip` for that version and extract it.
3. Right-click `install.cmd` and choose *Run as administrator*. Windows may first warn that the
   file comes from the internet.

**Then, on both**

On Ubuntu, put `sudo` before the two commands which change settings. On Windows, open the Command
Prompt as administrator and go to the Veyon folder first: `cd "C:\Program Files\Veyon"`. The same
holds for the commands further down.

1. By default the teacher PC's own subnet is scanned. For other ranges:
   `veyon-cli config set NetworkScan/Subnets "192.168.1.0/24 192.168.2.10-40"`
2. With some lab PCs switched on, run `veyon-cli networkscan scan`. It lists them by name.
3. `veyon-cli networkscan enable`, restart Veyon Master and tick your rooms once.

## Daily use

- A switched-off PC stays in the list as offline. Veyon's *Power on* sends it a Wake-on-LAN
  packet, which works only if the PC's BIOS allows it.
- See what is known: `veyon-cli networkscan list`
- Remove a PC that is gone: `veyon-cli networkscan forget LAB2-PC08` (or `forget all`).
  A PC not seen for 90 days is dropped by itself.

## Settings

In Veyon Configurator, page **Network scan**: address ranges, room for other computer names and
*Scan now*. How often Master scans: page **General**, *Network object directory*, update interval
(default 60 s). Ranges leave out the teacher PC itself; to list it too, add its address by itself.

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

- Ubuntu: `sudo veyon-cli networkscan disable` brings back your previous computer list, unchanged.
  `sudo apt remove veyon-network-scan` uninstalls the add-on.
- Windows: run `uninstall.cmd` from the `.zip` as administrator. It does both.

## After a Veyon upgrade

The add-on fits exactly one Veyon version. Get the file made for the new version from Releases, or
build it yourself, install it as above, then run `veyon-cli networkscan enable` again. On Ubuntu,
`apt` asks to remove the old add-on while upgrading Veyon.

## Build

**Ubuntu** 24.04 or 26.04, with the `veyon` package installed:

```sh
./build.sh
```

It installs the build tools it needs, downloads the sources of your Veyon version (for their
headers) and writes the `.deb` next to the script.

**Windows** 10 or 11, with Veyon, [git](https://git-scm.com) and
[Python 3](https://www.python.org) installed:

```bat
powershell -ExecutionPolicy Bypass -File build.ps1
```

It downloads the Qt version your Veyon was built with and its compiler, builds QCA and the add-on,
and writes the `.zip` next to the script. Nothing is installed system-wide; it all goes into
`build\windows`.

The [workflow](.github/workflows/build.yml) does the same for each Veyon version listed in it and
tests the result: [tests/smoke.sh](tests/smoke.sh) on Ubuntu, [tests/smoke.ps1](tests/smoke.ps1) on
Windows.

- **New Veyon version:** add it, with the SHA-256 of its packages, to the lists in the workflow.
- **New release:** set the version in `CMakeLists.txt`, then publish a release on GitHub (or push a
  tag) with the matching name, such as `v1.1`. The workflow attaches the files to it.

## If something is wrong

| What you see | Cause |
|---|---|
| The scan finds nothing | Wrong range, or the PCs are off |
| `refused our authentication key` | That PC does not have your public key |
| A PC listed by its IP address | Its Veyon is older than 4.8 and reports no name |
| Two tiles `NAME (xx:yy)` | Two PCs share one computer name; rename one |
| `module not found` for `networkscan` | The add-on is not installed, or was built for another Veyon version |

## How far it is tested

Every change is built and tested automatically:

- **Ubuntu 24.04 and 26.04:** the `.deb` is installed, and a real Veyon Server on a second network
  address has to be found and named.
- **Windows Server 2022 and 2025:** the `.zip` is installed with `install.cmd`; a Veyon Server on the
  same machine has to be found by the command line and by Veyon Master, then `uninstall.cmd` has to
  remove the add-on. The MAC address lookup is compared with what Windows itself shows. GitHub has no
  Windows 10 or 11 machines.

Also tried by hand, in simulations on Ubuntu 24.04: virtual PCs, each with its own network address
and a real Veyon Server, watched from a real Veyon Master.

- Veyon 4.11.4, with 16 PCs: changed and swapped addresses, new and switched-off PCs, a wrong key,
  two PCs with one name, and 125 random on/off/address changes under a memory checker.
- Veyon 4.11.7, with 7 PCs: rooms and screens, a changed address, a switched-off and a new PC.

**Not tested yet: a Windows 10 or 11 teacher PC, real lab PCs, a real network, Deep Freeze.** Reports
are welcome.

Not affiliated with the Veyon project. Licence: [GPL-2.0-or-later](LICENSE), like Veyon.
