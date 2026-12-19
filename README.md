# xgm-egpu

Run an ASUS XG Mobile eGPU on an ordinary Linux distribution: ROG Flow laptops and the ROG Ally,
with an official XG Mobile dock or a DIY one built from
[osy/XG_Mobile_Station](https://github.com/osy/XG_Mobile_Station).

It is one shell script, `xgm-egpu`, and two config files. One command turns the eGPU on, one turns it
off. This repo also holds the write-up of why the obvious ways of doing it hang or kill the machine.
It is not a SteamOS plugin: on SteamOS or Bazzite in Gaming Mode use
[Kentronix57/Decky-Loader-XGMobile-Manager](https://github.com/Kentronix57/Decky-Loader-XGMobile-Manager).

> **Read [docs/RECOVERY.md](docs/RECOVERY.md) before the first run.** The laptop's firmware remembers
> that the eGPU is switched on, across reboots and even forced power-offs. If it switches over and no
> eGPU appears, you have no discrete GPU, and with the dock attached the laptop may not boot. Getting
> out of that takes five minutes if you know how beforehand.

## Will it work on my machine?

| Laptop | Dock | GPU | Result |
|---|---|---|---|
| ROG Flow X13 GV301QH (2021) | DIY osy Lite v0.6.1 | RTX 3060 | **works**: PCIe Gen3 x8; games on the laptop screen or on a monitor plugged into the eGPU |
| ROG Flow X13 GV302XI (2023), RTX 4070 inside | DIY osy Lite v0.6 | RTX 5070 | **works** with the GPU mode set to Integrated; laptop screen, and a monitor on the eGPU since 2026-11-20 |
| ROG Ally RC71L | not reported | RTX 5070 | **works**: PCIe Gen4 x4, desktop mode |
| ROG Ally RC71L | DIY osy | RTX 3080 | in progress |

[HARDWARE.md](HARDWARE.md) has the full rows (BIOS, kernel, driver, link speed, what each one needed),
dock revisions and per-model tips from the osy community. Machine not listed? Try it and add a row,
working or not: `xgm-egpu report` prints it.

## What you need

- A ROG Flow or Ally with the XG Mobile port, and an XG Mobile or osy dock.
- Your distribution's NVIDIA driver. Proton games need nothing more; OpenGL games need `prime-run`
  from the `nvidia-prime` package (CachyOS does not install it by default).
- The laptop on mains power when switching.
- Kernel headers for the running kernel (`linux-cachyos-headers` on CachyOS, `linux-headers` on Arch).
  `go` builds a small helper module from [kmod/](kmod/) on first use, so NVIDIA's driver treats the
  XG Mobile like a Thunderbolt eGPU. Without it everything still works, but if the eGPU's link ever
  drops, getting it back takes a reboot. `--no-external-hook` skips it.
- Tested on KDE Plasma (Wayland). The desktop helper (`desktop pin`) is KDE-only.

## Install

```sh
git clone https://github.com/ItzSkyeYT/xgm-egpu
cd xgm-egpu
sudo ./install.sh --link       # puts xgm-egpu in /usr/local/bin (as a link, so a git pull updates it)
xgm-egpu detect                # read-only: what it worked out about your machine
xgm-egpu status                # read-only: egpu_connected must be 1 with the dock attached
```

Then once, on KDE: `xgm-egpu desktop pin` (no sudo), and log out and back in. It stops the desktop
from holding the NVIDIA GPU, so the eGPU can be switched on and off without ending your session.

**On a Flow with an NVIDIA GPU inside, use Integrated mode.** Set the GPU mode to Integrated (Eco in
G-Helper or Armoury Crate, Integrated in ROG Control Center, or `supergfxctl -m Integrated`) and
reboot before `go`. With the internal GPU already off there is nothing to eject, and the eject is the
fragile part. On a 2023 X13 with an RTX 4070 inside this worked first time where Hybrid mode failed.
The 2021 reference X13 also works in Hybrid mode. See
[TROUBLESHOOTING](docs/TROUBLESHOOTING.md#on-a-flow-with-an-nvidia-dgpu-go-fails-or-the-machine-panics-in-hybrid-mode).

## Everyday use

There are two ways to run it. Start with the first.

### Games on the laptop screen (render mode)

Dock connected and locked, laptop on mains:

```sh
sudo xgm-egpu go
```

`go` says which of its four stages it is in. It checks the settings it needs and fixes them on the
first run, switches the eGPU on, then proves it works (`nvidia-smi` at Gen3, and an OpenGL check run as
you in your session). The switch can take up to two minutes: slow is not stuck.

Then play:

- Steam and Proton games (DXVK, VKD3D) find the eGPU by themselves: no launch options.
- OpenGL games, and some native Vulkan ones, otherwise run on the laptop's own GPU: give them
  `prime-run %command%`. Without `nvidia-prime` installed, Steam silently fails to start them.
- Add `mangohud` to see which GPU a game is on. Native Wayland games need `SDL_VIDEODRIVER=x11`.

To turn it off, `sudo xgm-egpu off`, or just shut down or reboot: while the eGPU is on, the shutdown
runs `off` first by itself.

### A monitor plugged into the eGPU (display mode)

Faster for games: on the RTX 3060, Watch Dogs 2 went from 27 to 41 fps (see
[How it works](#how-it-works)). In this order:

1. `sudo xgm-egpu go --display`: `go` with the eGPU's display outputs switched on.
2. `xgm-egpu desktop pin --outputs` (no sudo): the desktop may now use the eGPU's ports, and still draws
   on the laptop's own GPU.
3. **Log out and back in.** KDE reads the pin only at login, and the eGPU has to be on by then.
4. System Settings → Display Configuration: switch the new screen on and place it, if it is off.

Two things change in this mode, because the desktop is now using the eGPU:

- `off` cannot run from the desktop. Press Ctrl+Alt+F3, log in there, and run `sudo xgm-egpu off`: it
  closes the login screen, switches the eGPU off and brings the login screen back. Or shut down.
- **If the eGPU loses its connection while a screen is on it, the whole laptop crashes** (a kernel
  panic), not just the game. On a DIY link that has not proven itself, stay in render mode. See
  [TROUBLESHOOTING](docs/TROUBLESHOOTING.md#the-whole-laptop-crashes-while-a-monitor-is-on-the-egpu).

Back to render mode: `xgm-egpu desktop pin` without `--outputs`, log out and in, then `sudo xgm-egpu go`.

### Gaming Mode (gamescope sessions: Bazzite, ChimeraOS, SteamOS-style)

A gamescope session draws on one GPU and drives only that GPU's outputs, so with the eGPU on, the
picture stays on the laptop screen and a monitor on the eGPU stays dark. The session script reads two
variables from `~/.config/environment.d/*.conf`:

```sh
# ~/.config/environment.d/egpu.conf
VULKAN_ADAPTER=10de:2487        # the eGPU's vendor:device id, from: lspci -nn | grep -i nvidia
OUTPUT_CONNECTOR=HDMI-A-2,*     # the eGPU's connector first, from: ls /sys/class/drm (while it is on)
```

Switch the eGPU on in display mode first (`xgm-egpu go --display`; gamescope needs its display node),
then switch to Gaming Mode. gamescope then holds the eGPU, so `off` runs from a text console. Untested
here (the reference machine runs KDE); the symptom was reported by an RTX 5070 user on the osy Discord.

## When something goes wrong

- **Laptop will not boot, screen black, or the eGPU stuck switched on:** [docs/RECOVERY.md](docs/RECOVERY.md).
- **Anything else:** [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md), listed by symptom.
- **Logs:** every `go`, `on`, `off`, `bind` and `reload-driver` writes its whole output to
  `/var/log/xgm-egpu/`, with the kernel log beside it. `xgm-egpu logs` lists them; after a failure,
  `xgm-egpu logs show` is what to paste into an issue.
- **After a crash:** the panic screen's QR code holds the kernel's last messages. Scan it with a phone
  and open the link: [panic.archlinux.org](https://panic.archlinux.org/panic_report/) decodes it in the
  browser. To have crash dumps saved to disk as well, see
  [TROUBLESHOOTING](docs/TROUBLESHOOTING.md#the-whole-laptop-crashes-while-a-monitor-is-on-the-egpu).

## How it works

The XG Mobile port takes PCIe lanes that normally belong to the laptop's own NVIDIA GPU (on the Flows)
and hands them to the dock. Switching is one write to the firmware, through the `asus-wmi` driver. The
hard part was keeping the link alive afterwards. Every run died about ten seconds after the NVIDIA
driver loaded: when the GPU left its top performance state, the driver retrained the PCIe link, and a
DIY link cannot finish a retrain at Gen3. The fix removes every reason to retrain. The whole hunt,
dead ends included, is in [FINDINGS.md](FINDINGS.md).

What `go` sets up:

| Piece | What it does | Why |
|---|---|---|
| `install-rules` | RTD3 off, runtime power management pinned on for the root port and the eGPU | RTD3 drops the link 10 s after idle; the port must never autosuspend |
| `drm nokms` | `nvidia_drm modeset=0`: the eGPU gets a render node only | no display engine bring-up; PRIME offload still works through system memory |
| `pcie gen3` | `NVreg_EnablePCIeGen3=1` | otherwise the driver treats Gen3 as forbidden on an unrecognised platform and pulls the link down |
| `on --freeze-link` | clocks locked at maximum (the GPU stays in P0), PCIe autonomous speed changes disabled on both ends | the idle-time speed downshift is the retrain that killed every run |
| `on --no-kms` seal | `/dev/null` bind-mounted over `/dev/nvidia-modeset` for the run | KDE and every PRIME client would otherwise bring the display engine up themselves |
| `desktop pin` | `KWIN_DRM_DEVICES` pinned to the laptop's card | otherwise KDE holds the internal GPU, and it would have to be killed for the eject |

The cost is about 40 W at idle on the dock, because the GPU never leaves P0.

**Render mode or display mode, measured** (Watch Dogs 2, High, 1536×960, Flow X13 + RTX 3060). Render
mode hands frames over through system memory without GPU fences, so the CPU and GPU take turns: 27 fps,
49 ms frames, the GPU at 58 W showing "96 % busy" while it waits. Display mode has the fences back:
41 fps (61 on average), 25 ms frames, the GPU at 70 W and 60-70 % busy, PCIe at ~1.3 GB/s of 6.5.
Beyond that the laptop's CPU is the limit (76-85 % at 94 °C).

`go` from a text console works too: it closes the login screen before switching and brings it back
afterwards, success or not (`--keep-desktop` skips that). Anything `--force-kill` has to close to free
the GPU (typically a browser with GPU acceleration) is started again afterwards, as you, in your session.

## Commands

Everyday: `go`, `off`, `status`, `detect`, `preflight`, `logs`, `report`, `link`. Settings:
`install-rules`, `drm`, `pcie`, `gsp`, `desktop`, `reload-driver`. Research: `on` with its options,
`bind`, `watch`, `capture`, `link-speed`, `ec`. `xgm-egpu --help` documents each one, and each has a
`--dry-run`.

## Other machines

Nothing to configure: the internal GPU, its device ID and the PCIe root port the XG Mobile shares lanes
with are worked out from sysfs (`xgm-egpu detect` shows the reasoning). Machines without an internal
NVIDIA GPU (the ROG Ally) are the easier case: nothing shares the lanes, so there is nothing to eject.
Detection only refuses to guess when a machine has several empty hotplug slots and no internal GPU;
then one line in `/etc/xgm-egpu.conf` (`ROOT_PORT=`) or `--root-port` settles it.
[docs/PORTING.md](docs/PORTING.md) explains how. Detection getting a machine wrong is a bug worth an
issue.

## A case for it

[`case/`](case/) is a printed enclosure for the osy Lite board, a desktop GPU and an ATX power supply:
no glue or adapters, held together by M3 screws in heat-set inserts (or, in the print-only variant, by
pegs and clips alone), ventilated for the GPU and the power supply separately, and drawn in OpenSCAD
with the board's geometry taken from osy's KiCad file. The defaults fit an Inno3D RTX 3060 Twin X2 OC
and a 160 mm Corsair RM-class power supply; three numbers change it for another card or power supply.
It carries the card's front the way a PC case does, using the board's own bracket slot and holder
holes. STLs, renders, a collision test and the print and assembly order are in
[`case/README.md`](case/README.md). The reference machine's eGPU has run in the printed case since
2026-12-19.

[`case-v2/`](case-v2/) is a design study of the same case with stiffness first: six steel tie rods, a
closed base, every wall bolted along all four edges. Nothing in it has been printed.

## Contributing

The most useful contribution is a row in [HARDWARE.md](HARDWARE.md). Run `xgm-egpu report` while the
eGPU is on (or as far as you got); it prints the row and the details an issue needs. "It died at stage
3" is as useful as "it works". See [CONTRIBUTING.md](CONTRIBUTING.md).

## Open questions

- Whether the idle speed downshift can be prevented without locking the clocks (a driver setting
  rather than P0 forever, which costs ~40 W at idle).
- How NVIDIA's open kernel modules (the 620 branch) behave on a DIY link. The reference machine
  moved to them on 2026-12-13; everything else in this README was found with the older proprietary
  modules (580).
- Why Hybrid mode panics on the 2023 X13 with an RTX 4070 inside, where Integrated mode works: an
  `xgm-egpu logs show` from such a run would say.
- Official docks: the reference machine is the most marginal build there is. An official dock may need
  none of `--freeze-link`.

## Documentation

- [docs/RECOVERY.md](docs/RECOVERY.md): a machine that will not boot, a stuck terminal, stuck firmware state
- [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md): symptom, cause, fix
- [FINDINGS.md](FINDINGS.md): the reverse engineering, the dead ends, the resolution
- [docs/PORTING.md](docs/PORTING.md): how detection works, and working the values out by hand
- [HARDWARE.md](HARDWARE.md): tested laptops, docks and GPUs

## Credits

- [osy/XG_Mobile_Station](https://github.com/osy/XG_Mobile_Station): the DIY dock, and `Docs/ACPI_Annotated.asl` and `Docs/Software.md`, the primary sources for all of this.
- [stensmir/xg-mobile-linux](https://github.com/stensmir/xg-mobile-linux): first to show that the sysfs write is all it takes on SteamOS.
- [Kentronix57/Decky-Loader-XGMobile-Manager](https://github.com/Kentronix57/Decky-Loader-XGMobile-Manager): the SteamOS/Bazzite implementation.
- Luke Jones and [asus-linux](https://asus-linux.org/): `asus-wmi` and `asus-armoury`.

## Maintenance and licence

Unmaintained by default: research published in case it helps, by someone with one machine. Issues are
read; fixes may be slow; forks are encouraged. MIT, see [LICENSE](LICENSE).
