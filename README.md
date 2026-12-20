<p align="center">
  <img src="docs/img/banner.png" alt="xgm-egpu: ASUS XG Mobile eGPUs on plain Linux" width="100%">
</p>

<p align="center">
  <img alt="Linux" src="https://img.shields.io/badge/Linux-any%20distro-1d2125?logo=linux&logoColor=white">
  <img alt="NVIDIA 580 and 620" src="https://img.shields.io/badge/NVIDIA-580%20%7C%20620-76b900?logo=nvidia&logoColor=white">
  <img alt="KDE Plasma on Wayland" src="https://img.shields.io/badge/KDE%20Plasma-Wayland-1d99f3?logo=kde&logoColor=white">
  <img alt="Licence: MIT" src="https://img.shields.io/github/license/ItzSkyeYT/xgm-egpu">
</p>

Plug a desktop graphics card into a ROG Flow or ROG Ally through the XG Mobile port, and use it on a
normal Linux distro. `sudo xgm-egpu go` switches the eGPU on, `sudo xgm-egpu off` switches it off,
and your desktop stays up the whole time.

It works with ASUS's own XG Mobile dock and with DIY docks built from
[osy/XG_Mobile_Station](https://github.com/osy/XG_Mobile_Station). On SteamOS or Bazzite in Gaming
Mode, use [Decky-Loader-XGMobile-Manager](https://github.com/Kentronix57/Decky-Loader-XGMobile-Manager)
instead.

## Why this exists

Switching the port over is one write to the laptop's firmware. Keeping the card alive afterwards is the
hard part: on a DIY dock, every simple attempt died about ten seconds after the NVIDIA driver loaded,
and some took the whole laptop down with them. This script is everything that had to change to stop
that, and [FINDINGS.md](FINDINGS.md) is the hunt, dead ends included.

## Quick start

> [!WARNING]
> **Read [docs/RECOVERY.md](docs/RECOVERY.md) first.** The firmware remembers that the eGPU is on, even
> across reboots and forced power-offs. If it ever switches over and no card shows up, the laptop is left
> without a GPU, and with the dock attached it may not boot. Five minutes to fix if you know how beforehand.

```sh
git clone https://github.com/ItzSkyeYT/xgm-egpu && cd xgm-egpu
sudo ./install.sh --link   # install (as a link: git pull updates it)
xgm-egpu detect            # read-only: what it found on your laptop
xgm-egpu status            # read-only: egpu_connected must say 1
xgm-egpu desktop pin       # KDE, once; then log out and back in
```

`desktop pin` keeps KDE off the NVIDIA GPU, so the eGPU can be switched on and off without ending your
session.

Then, with the dock plugged in, its cable bar locked and the laptop on mains power:

```sh
sudo xgm-egpu go           # on (up to two minutes: slow is not stuck)
sudo xgm-egpu off          # off, or just shut down: it runs by itself
```

Steam and Proton games find the eGPU on their own. OpenGL games need `prime-run %command%` as their
launch options (from the `nvidia-prime` package).

> [!TIP]
> **A Flow with an NVIDIA GPU inside?** Set the GPU mode to Integrated first (Eco in G-Helper or Armoury
> Crate, Integrated in ROG Control Center, or `supergfxctl -m Integrated`) and reboot. Then there is no
> internal GPU to eject, and the eject is the fragile part. A 2023 X13 with an RTX 4070 inside worked
> first time that way after Hybrid mode failed. The 2021 reference X13 works in Hybrid mode too.
> [More](docs/TROUBLESHOOTING.md#on-a-flow-with-an-nvidia-dgpu-go-fails-or-the-machine-panics-in-hybrid-mode).

## Will it work on my machine?

| Laptop | Dock | GPU | Result |
|---|---|---|---|
| ROG Flow X13 GV301QH (2021) | DIY osy Lite v0.6.1 | RTX 3060 | ✅ PCIe Gen3 x8, laptop screen and a monitor on the eGPU |
| ROG Flow X13 GV302XI (2023), RTX 4070 inside | DIY osy Lite v0.6 | RTX 5070 | ✅ in Integrated mode, laptop screen and a monitor on the eGPU |
| ROG Ally RC71L | not reported | RTX 5070 | ✅ PCIe Gen4 x4, desktop mode |
| ROG Ally RC71L | DIY osy | RTX 3080 | 🚧 in progress |

Not listed? Try it and add a row, working or not: `xgm-egpu report` prints one.
[HARDWARE.md](HARDWARE.md) has the full details per machine.

## What you need

- A ROG Flow or Ally with the XG Mobile port, and an XG Mobile or osy dock.
- Your distro's NVIDIA driver, and `nvidia-prime` if you play OpenGL games.
- Kernel headers for the running kernel (`linux-cachyos-headers` on CachyOS, `linux-headers` on Arch).
  `go` builds a small helper from [kmod/](kmod/) with them, so that if the eGPU's link ever drops you
  don't need a reboot to get it back ([why](docs/TROUBLESHOOTING.md#after-a-link-drop-off-and-go-fail-and-only-a-reboot-helps)).
  The helper isn't signed, so with Secure Boot on, the kernel may refuse to load it. Sign it with the same
  key as your NVIDIA modules (it's built in `/var/lib/xgm-egpu/kmod/<kernel>/`), or go without it: `go`
  says so and carries on.
- KDE Plasma on Wayland is what it's tested on. Everything but `desktop pin` works elsewhere too.

## Two ways to play

| | Render mode: `go` | Display mode: `go --display` |
|---|---|---|
| Picture on | the laptop's own screen | a monitor plugged into the eGPU |
| Speed | good | best (Watch Dogs 2: 27 → 41 fps) |
| Switching off | from the desktop | from a text console (Ctrl+Alt+F3) |
| If the link drops | the game crashes | the whole laptop crashes |

Start with render mode. It's the one that forgives mistakes.

### Render mode

`sudo xgm-egpu go`, and play. `go` walks through four stages and says which one it's in: it fixes the
settings it needs on the first run, switches the eGPU on, then proves it works (`nvidia-smi` at Gen3,
and an OpenGL check run in your session).

- Proton games (DXVK, VKD3D) need no launch options.
- OpenGL games, and some native Vulkan ones, need `prime-run %command%`. Without `nvidia-prime`
  installed, Steam silently fails to start them.
- `mangohud %command%` shows which GPU a game is on. Native Wayland games need `SDL_VIDEODRIVER=x11`.

### Display mode

1. `sudo xgm-egpu go --display`
2. Log out and back in. At login, `desktop pin` sees that `go --display` ran and makes the eGPU KDE's
   main GPU, so it draws there and drives its monitor directly.
3. If the new screen is off: System Settings → Display Configuration, switch it on and place it.

To switch off, press Ctrl+Alt+F3, log in there and run `sudo xgm-egpu off`: it closes the login screen,
switches the eGPU off and brings the login screen back. Or just shut down. Back to render mode: `off`
as above, then `sudo xgm-egpu go`. Pinned with `--outputs` before? Run `xgm-egpu desktop pin` once more:
that older layout copies every frame for the eGPU's monitor through the CPU.

> [!CAUTION]
> In display mode, if the eGPU loses its connection, the whole laptop crashes, not just the game. Lock
> the cable bar, and on a DIY link that hasn't proven itself yet, stay in render mode.
> [More](docs/TROUBLESHOOTING.md#the-whole-laptop-crashes-while-a-monitor-is-on-the-egpu).

<details>
<summary><b>Gaming Mode</b> (gamescope sessions: Bazzite, ChimeraOS, SteamOS-style)</summary>

A gamescope session draws on one GPU and only drives that GPU's outputs, so with the eGPU on, the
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

</details>

## When something goes wrong

- **Won't boot, black screen, or the eGPU stuck on:** [docs/RECOVERY.md](docs/RECOVERY.md).
- **Anything else:** [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md), sorted by symptom.
- **Logs:** every run saves its full output and the kernel log in `/var/log/xgm-egpu/`.
  `xgm-egpu logs show` prints the last one, ready to paste into an issue.
- **After a crash:** scan the QR code on the panic screen with your phone and open the link;
  [panic.archlinux.org](https://panic.archlinux.org/panic_report/) decodes the kernel's last words.

## How it works

The XG Mobile port borrows PCIe lanes that normally belong to the laptop's own GPU and hands them to
the dock. Flipping that switch is one firmware call through the `asus-wmi` driver. What killed every
early run came after: about ten seconds in, when the GPU dropped out of its top performance state, the
NVIDIA driver retrained the PCIe link, and a DIY link can't finish a retrain at Gen3. So `go` removes
every reason for the link to retrain.

<details>
<summary><b>What <code>go</code> sets up, piece by piece</b></summary>

| Piece | What it does | Why |
|---|---|---|
| `install-rules` | RTD3 off, runtime power management pinned on for the root port and the eGPU | RTD3 drops the link 10 s after idle; the port must never autosuspend |
| `drm nokms` | `nvidia_drm modeset=0`: the eGPU gets a render node only | no display engine bring-up; PRIME offload still works through system memory |
| `pcie gen3` | `NVreg_EnablePCIeGen3=1` | otherwise the driver treats Gen3 as forbidden on an unrecognised platform and pulls the link down |
| `on --freeze-link` | clocks locked at maximum (the GPU stays in P0), PCIe autonomous speed changes disabled on both ends | the idle-time speed downshift is the retrain that killed every run |
| `on --no-kms` seal | `/dev/null` bind-mounted over `/dev/nvidia-modeset` for the run | KDE and every PRIME client would otherwise bring the display engine up themselves |
| external-GPU helper | a kretprobe makes NVIDIA's driver treat the XG Mobile like a Thunderbolt eGPU | on the 620 driver a link drop otherwise wedges the PCIe hotplug lock until a power cycle |
| `desktop pin` | KDE on the laptop's card and off the NVIDIA driver; in display mode, after `go`, the eGPU as KDE's main GPU | a KDE holding NVIDIA has to be killed for the eject, and a link drop then hangs until a power cycle |

The cost is about 40 W at idle on the dock, because the GPU never leaves P0.

</details>

<details>
<summary><b>Why display mode is faster</b></summary>

Measured with Watch Dogs 2 (High, 1536×960, Flow X13 + RTX 3060). Render mode hands frames over through
system memory without GPU fences, so the CPU and GPU take turns: 27 fps, 49 ms frames, the GPU at 58 W
showing "96 % busy" while it waits. Display mode has the fences back: 41 fps (61 on average), 25 ms
frames, the GPU at 70 W and 60-70 % busy, PCIe at about 1.3 GB/s of 6.5. Beyond that, the laptop's CPU
is the limit (76-85 % at 94 °C).

</details>

`go` also works from a text console: it closes the login screen first and brings it back afterwards,
success or not (`--keep-desktop` skips that). Anything it has to close to free the GPU, typically a
browser with GPU acceleration, is started again afterwards in your session.

**Commands.** Everyday: `go`, `off`, `status`, `detect`, `preflight`, `logs`, `report`, `link`.
Settings: `install-rules`, `drm`, `pcie`, `gsp`, `desktop`, `reload-driver`. Research: `on` with its
options, `bind`, `watch`, `capture`, `link-speed`, `ec`. `xgm-egpu --help` covers each one, and each has
a `--dry-run`.

**Other machines.** Nothing to configure: the internal GPU and the PCIe root port the XG Mobile shares
lanes with are worked out from sysfs, and `xgm-egpu detect` shows its reasoning. The Ally is the easier
case, with no internal NVIDIA GPU to eject. Detection only refuses to guess when a machine has several
empty hotplug slots and no internal GPU; then `ROOT_PORT=` in `/etc/xgm-egpu.conf` settles it
([docs/PORTING.md](docs/PORTING.md)). A machine it gets wrong is a bug worth an issue.

## A case for it

<img src="case/docs/img/outside.png" alt="The printed case, rendered" width="420" align="right">

[`case/`](case/) is a 3D-printed enclosure for the osy Lite board, a desktop GPU and an ATX power
supply. No glue or adapters: M3 screws in heat-set inserts, or pegs and clips alone in the print-only
variant. The GPU and the power supply get their own ventilation, and the board's geometry comes straight
from osy's KiCad file. The defaults fit an Inno3D RTX 3060 Twin X2 OC and a 160 mm Corsair RM-class power
supply; three numbers change it for other parts. STLs, renders and the print and assembly order are in
[`case/README.md`](case/README.md). The reference eGPU has lived in one since 2026-12-19.

[`case-v2/`](case-v2/) is a stiffer design study (steel tie rods, a closed base, every wall bolted on all
four edges). Nothing in it has been printed yet.

<br clear="right">

## Open questions

- Whether the idle speed downshift can be stopped without locking the clocks, which costs about 40 W at
  idle.
- NVIDIA's open modules (the 620 branch, on the reference machine since 2026-12-13) dropped the link in
  every game until the external-GPU helper went in, and far less since: one drop in about three hours,
  on an idle desktop. Why the helper makes the difference isn't known yet
  ([FINDINGS](FINDINGS.md#a-link-drop-that-needs-a-reboot-the-620-open-driver)).
- In display mode, a link drop still freezes the desktop even with the helper: KDE is drawing on the card
  that vanished, and NVIDIA's display layer hangs tearing down a screen in use (2026-12-20).
- Why Hybrid mode panics on the 2023 X13 with an RTX 4070 inside: an `xgm-egpu logs show` from such a
  run would tell.
- Official docks: the reference machine is about as marginal as a build gets. An official dock may not
  need `--freeze-link` at all.

## Contributing

The most useful thing you can add is a row in [HARDWARE.md](HARDWARE.md). Run `xgm-egpu report` while
the eGPU is on, or as far as you got: "it died at stage 3" helps as much as "it works". See
[CONTRIBUTING.md](CONTRIBUTING.md).

## Documentation

- [docs/RECOVERY.md](docs/RECOVERY.md): a laptop that won't boot, a stuck terminal, stuck firmware state
- [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md): symptom, cause, fix
- [FINDINGS.md](FINDINGS.md): the reverse engineering, the dead ends, the fixes
- [docs/PORTING.md](docs/PORTING.md): how detection works, and finding the values by hand
- [HARDWARE.md](HARDWARE.md): tested laptops, docks and GPUs

## Credits

- [osy/XG_Mobile_Station](https://github.com/osy/XG_Mobile_Station): the DIY dock, and `Docs/ACPI_Annotated.asl` and `Docs/Software.md`, the primary sources for all of this.
- [stensmir/xg-mobile-linux](https://github.com/stensmir/xg-mobile-linux): first to show that the sysfs write is all it takes on SteamOS.
- [Kentronix57/Decky-Loader-XGMobile-Manager](https://github.com/Kentronix57/Decky-Loader-XGMobile-Manager): the SteamOS and Bazzite version.
- Luke Jones and [asus-linux](https://asus-linux.org/): `asus-wmi` and `asus-armoury`.

## Licence

MIT, see [LICENSE](LICENSE). Research published in case it helps, by someone with one machine: issues
are read, fixes may be slow, forks are welcome.
