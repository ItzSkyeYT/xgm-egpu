# Troubleshooting

Symptom → cause → fix. For anything that has left the machine unusable, go
straight to [RECOVERY.md](RECOVERY.md).

Always start with the read-only command:

```sh
xgm-egpu status
```

---

## The card enumerates, binds, then dies about 10 s later (Xid 79, link 8.0 → 5.0 GT/s)

This is the one. The NVIDIA driver retrains the PCIe link when the GPU leaves
P0 after init, and a marginal link does not survive a retrain at Gen3. Zero
AER errors, flat power, a clean Link Down. `go` applies the fix: `pcie gen3`
so the driver may keep Gen3, and `--freeze-link` so the GPU stays in P0 with
the autonomous-speed bits disabled on both ends. If it still dies **with** a
`LINK SPEED CHANGED` line in the watch, the firmware ignored the freeze; cap
the link instead: `sudo xgm-egpu on --no-kms --link-gen 2 --force-kill` (no
equalization at Gen2, 4 GB/s). [FINDINGS §8](../FINDINGS.md#8-the-ten-second-link-death--rtd3-was-not-the-cause).

---

## `egpu_connected = 0`

**The EC does not see your dock.** Nothing else in this repo will help until
this reads `1`. Activation is refused with `-ENOENT` by design.

Check, in order:

1. **Is the connector fully seated and locked?** The AML checks a *lock* bit
   separately from the connect bit and refuses to proceed without it.
2. **Is the machine on AC?** The AML fails if AC is lost. `xgm-egpu status`
   reports this.
3. **Is the dock powered?** DIY docks have their own ATX supply.
4. **Did you connect while the system was running?** On Windows the XGM cable
   must be attached with the OS already up. Cold-boot attachment is not the
   supported path.

Watch for the EC event when you plug in:

```sh
sudo dmesg -w | grep -i 'unknown key code'
```

`0xb9` on connect means the EC saw it. No event at all means the detect line is
not reaching the EC — a hardware problem, not a software one.

---

## `refusing to proceed — close these first`

Both `on` and `off` refuse to write while anything holds `/dev/nvidia*`, because
writing then would park your shell in unkillable `D` state. The message lists
the processes.

Close them, or override:

```sh
sudo xgm-egpu on  --force-kill      # SIGTERM, wait 3s, SIGKILL
sudo xgm-egpu off --force-kill
```

Note this applies to `off` as well, which matters because `off` is the recovery
path — see [RECOVERY.md](RECOVERY.md).

Common holders: `nvidia-powerd` and `nvidia-persistenced` (stopped automatically),
then browsers, Electron apps, VMs, and compositors.

`lsof` is used to find them when present; otherwise the script walks `/proc`
itself, so a missing `lsof` no longer causes the check to silently pass.

**If the list names half your system** (systemd, NetworkManager, your shell,
`lsof` itself), you have a version from before 2026-10-28: there, `lsof` could
report every process on a machine with no NVIDIA device on the bus, and
`--force-kill` would have signalled all of them. Update first. Now only
processes with an NVIDIA node actually open are listed, and `--force-kill`
checks each one again in `/proc` and never signals PID 1.

---

## On a Flow with an NVIDIA dGPU, `go` fails or the machine panics in Hybrid mode

Switch the GPU mode to Integrated and reboot, then run `go` again: Eco in
G-Helper or Armoury Crate, Integrated in ROG Control Center, or
`supergfxctl -m Integrated`. With the internal dGPU already off, activation has
nothing to eject and the compositor has no NVIDIA device to hold, which removes
the two steps that fail most.

Reported on a 2023 X13 with an RTX 4070 dGPU and an RTX 5070 in a DIY Lite
v0.6 dock (osy Discord, 2026-11-12). In Hybrid mode `go` would not run after
`desktop pin` and a log-out, and from a TTY it went further but the machine hit
a kernel panic a while later. In Integrated mode the first `go` brought the
RTX 5070 up and `nvidia-smi` saw it. The reference 2021 X13 works in Hybrid
mode, with the eject.

The panic was most likely `xgm-egpu`'s own hang capture. The log of the run
from the TTY stops at `Writing 1 to egpu_enable`, the write that ejects the internal
RTX 4070, and the capture then turned any task blocked for more than 30 s into
a panic. An eject that slow is a stall, not necessarily a death:
[Findings §3](../FINDINGS.md#3-blocking-is-structural-and-slow-is-not-stuck)
has one that took 856 s and completed. Since 2026-11-13 the capture logs a
blocked task with its stack and the run keeps waiting. Why the RTX 4070's eject
is that slow is not known yet; Integrated mode avoids it altogether.

If Hybrid mode panics for you too, two things are useful in an issue: the log
of that run (`xgm-egpu logs` lists the runs, `xgm-egpu logs show` prints one,
kernel log included), and what the kernel recorded at the panic:

```sh
sudo xgm-egpu capture read
```

On versions before 2026-11-13, and on CachyOS, the EFI backend that holds that
record is switched off again at every boot, so turn it on first or `capture
read` finds nothing:

```sh
echo 0 | sudo tee /sys/module/efi_pstore/parameters/pstore_disable
```

---

## `off` from the desktop: `kwin_wayland ... holds the GPU`

Unless it is told otherwise, kwin opens every GPU it finds, including one that
appears while you are logged in. After `go` it holds the eGPU, and `off` would
have to kill it, which ends your session, so `off` refuses.

`desktop pin` (no sudo), then log out and back in once. It *pins* kwin to the
laptop's own GPU, so kwin never opens an NVIDIA device. `desktop unpin` is the
opposite: it removes the pin, and kwin goes back to grabbing every GPU.
Games still run on the eGPU with `prime-run`; the pin only decides where kwin
draws the desktop.

```sh
xgm-egpu desktop pin
# log out, log in, go, then:
sudo xgm-egpu desktop status     # wants: the laptop's card, and "kwin holds NVIDIA: 0 fds"
```

If `status` shows a valid pin and kwin still holds NVIDIA fds, list them and
put that in an issue:

```sh
sudo ls -l /proc/$(pgrep -x kwin_wayland)/fd | grep -E 'nvidia|dri'
```

`desktop pin --outputs` (a monitor on the eGPU's own ports) lets kwin hold the
eGPU on purpose; `off` then runs from a TTY.

You do not need `off` before shutting down. While the eGPU is on, a shutdown
guard runs `off` as part of any reboot or power-off (look for `shutdown guard
armed` in the `go` output), and `xgm-egpu logs` shows that run afterwards.

---

## Write hangs, process unkillable, `Ctrl-C` does nothing

See [RECOVERY.md § terminal wedged](RECOVERY.md#symptom-terminal-wedged-process-unkillable).

Short version: something holds `/dev/nvidia*` open. Usually `nvidia-powerd`.

```sh
sudo fuser -v /dev/nvidia*
sudo systemctl stop nvidia-powerd nvidia-persistenced
```

Use `xgm-egpu on` instead of writing sysfs by hand — it does this for you and
never blocks your shell indefinitely.

---

## The write "timed out"

**It probably worked.** See [Findings §2](../FINDINGS.md#2-a-timed-out-write-has-usually-already-succeeded).

The EC commits *before* the blocking part. Reading `current_value` back as `0`
tells you nothing. Do not retry — a second write queues behind the first and
makes things worse.

Wait. Then check:

```sh
lspci -nn | grep -i 10de
sudo dmesg | tail -40
```

---

## Machine dies instantly, nothing in the log

**You tore down too much before the write.** This is the counterintuitive one —
see [Findings §6](../FINDINGS.md#6-less-teardown-not-more).

Do **not** unload the NVIDIA modules, unbind the driver, or remove the PCI
device beforehand. The firmware polls for the OS to complete a real eject; if
you have already removed everything, there is no eject to complete.

```sh
sudo xgm-egpu on --release minimal     # the default, and the only one that survives
```

If you were experimenting with `--release unload` or `--release remove`, stop.
They exist only to reproduce the failing approaches for comparison.

---

## GPU appears, then `Xid 79 — GPU has fallen off the bus`

If it happens ~10 s after the driver binds, see the first section: it is the
link retrain, not power management. If it happens at idle with `install-rules`
not applied, it is runtime power management. See [Findings §7](../FINDINGS.md#7-runtime-power-management-drops-the-link).

```sh
sudo xgm-egpu install-rules
```

Verify both port and endpoint are pinned:

```sh
cat /sys/bus/pci/devices/0000:00:01.1/power/control     # want: on
cat /sys/bus/pci/devices/<egpu-bdf>/power/control       # want: on
```

`pcie_port_pm=off` alone is **not** sufficient — it does not cover the endpoint.

---

## After a link drop, `off` and `go` fail and only a reboot helps

The symptoms, in order: the game crashes or the screen on the eGPU freezes, the kernel log shows
`Xid 79` and then `Attempting to remove device 0000:01:00.0 with non-zero usage count!`, `off` refuses or
hangs, and the reboot later sits on a black screen until you hold the power button.

NVIDIA's driver treats a card it does not recognise as external as if it were built in: when its link drops,
it waits for every user of the card to let go before removing it. On the 620 open driver that count can leak,
so the wait never ends, and it holds the lock every later eGPU switch needs. Closing programs does not help
(on the reference machine nothing at all held the card and the wait still ran for ten minutes).
[FINDINGS](../FINDINGS.md#a-link-drop-that-needs-a-reboot-the-620-open-driver) has the evidence.

`go` works around it by loading a small helper module (`kmod/xgm_egpu_external.c`) right before it switches
the eGPU on: NVIDIA then handles the XG Mobile like a Thunderbolt eGPU, and for those its own code skips the
wait and removes a dead card straight away (seen on the first drop with it loaded, 2026-12-20). In display
mode that is not enough: the desktop is drawing on the card that vanished, and the teardown hangs in NVIDIA's
display layer instead. Check that the helper is active for the current run:

```sh
journalctl -k -b | grep xgm_egpu_external    # want: "... now 1 (treated as an external GPU)"
```

`go` prints the same as `eGPU handled as an external GPU (the hook fired)`. If it says the hook did not fire,
or that it could not build it, install the kernel headers for your running kernel and run `go` again. Once a
drop has already happened without the hook, a reboot is the only way out: unplug the dock first, and expect to
hold the power button if the shutdown stalls.

---

## GPU appears and binds, but will not initialise

```
NVRM: Xid 154, GPU Reset Required
nvidia-modeset: Error while waiting for GPU progress
```

**Unsolved.** Two things to try, cheapest first:

1. **Power-cycle the dock at the mains.** No host reboot removes power from a
   card fed by the dock's own supply. A GPU latched into "reset required" stays
   latched across host reboots. Off, 30 seconds, on.
2. **Disable Resizable BAR** in the BIOS ("Re-Size BAR Support" / "Above 4G
   Decoding").

If either works, please open an issue.

---

## Link is stuck at Gen1, or dies at higher speeds

Resolved: the link is fine at any steady speed and dies when *retrained* at
Gen3. See the first section. What follows is the earlier, superseded advice.

```sh
xgm-egpu link                    # current speed, width, error counters
sudo xgm-egpu link-speed 1       # pin Gen1 and retrain
```

On the reference machine Gen1 is stable and Gen2/Gen3 cannot complete training.
`--link-gen 1` is the working mitigation.

Do **not** set ASPM to `performance` — it sounds right and made things strictly
worse.

If you have an official dock, your link speed is the most useful data point
anyone can contribute to this repo.

---

## Boot hangs with the dock attached

See [RECOVERY.md](RECOVERY.md#symptom-the-machine-will-not-boot-with-the-dock-attached).

Force off → **unplug the dock** → boot → `sudo xgm-egpu off` → reboot.

---

## `sudo xgm-egpu` says "command not found"

`~/.local/bin` is on your interactive `PATH` but not on sudo's `secure_path`.

```sh
sudo ln -sf "$(command -v xgm-egpu)" /usr/local/bin/xgm-egpu
```

`install.sh` does this for you.

---

## `no external NVIDIA device appeared after 20s`

The write went through and the firmware switched the lanes, but no GPU showed
up on the bus. The tool now says which case you are in:

- **`pending_reboot` went from 0 to 1 on that write** (the kernel also logs
  *"Success changing the eGPU status, a reboot is strongly advised"*): the
  firmware powered the dock, read the GPU's ID over the link and got nothing
  back. On the osy boards the cable LED is red at this point. This is a
  hardware fault on the dock side, and rebooting does not fix it. Check, one change at a
  time: the GPU seated in the slot, its 8-pin, the dock's PSU on; the XGM cable
  fully in at both ends (40-pin connectors home, bar locked, shield screw
  tight); then another cable, another board, the GPU in a desktop. Fans
  spinning only proves the card has power. If Windows fails the same way on the
  same machine, that settles it. Seen on a 2023 Flow X13 with an osy board
  (2026-10-27): another cable and the 0.6 board fixed it.
- **Otherwise:** look at `dmesg | grep -iE 'pci|asus|egpu|pciehp' | tail -40`
  for a link that came up and went down again, and see the link sections below.

Either way `egpu_enable` is now 1 and stays 1 across reboots: unplug the XGM
cable and run `sudo xgm-egpu off` to get the internal dGPU back
([RECOVERY.md](RECOVERY.md)).

---

## `ROOT_PORT` was not detected, or you had to set it by hand

The port is normally found as the parent bridge of the internal dGPU, which only
works while that GPU is visible. Three things hide it:

- **Eco mode** (`dgpu_disable=1`, from G-Helper or Armoury Crate, or a Linux
  tool that sets the same switch).
- **Linux's Integrated mode** (`supergfxctl -m Integrated`, ROG Control Center),
  which takes the dGPU off the bus without setting `dgpu_disable`.
- **`egpu_enable` still 1** from an earlier attempt, here or in Windows. Unplug
  the XGM cable, `sudo xgm-egpu off`, then `detect`.

None of these is a reason to leave Integrated or Eco mode: on a Flow with an
NVIDIA dGPU it is the easier way to run the eGPU (next section). Since
2026-10-28 detection reads the port from ACPI when the dGPU is hidden: the
bridge whose ACPI node holds the dGPU's `PEGP` (`0000:00:01.1` on the 2021 and
2023 Flow X13). Since 2026-11-13 that includes Linux's Integrated mode, once a
`detect` has seen the dGPU on this machine (it remembers it). If detection
still finds nothing, run `xgm-egpu detect` once in Hybrid mode, or set
`ROOT_PORT=` in `/etc/xgm-egpu.conf`. `xgm-egpu detect` prints where its answer
came from, and warns if a hand-set `ROOT_PORT` disagrees with ACPI. To check by
hand, with the internal dGPU visible:

```sh
lspci -D | grep -i nvidia     # e.g. 0000:01:00.0
basename "$(dirname "$(readlink -f /sys/bus/pci/devices/0000:01:00.0)")"   # e.g. 0000:00:01.1
```

---

## A monitor on the eGPU stays black

Plain `go` is render-only and keeps the card's display engine off, so the
monitor is detected but never lights up. Use `go --display`, then
`desktop pin --outputs`, then log out and in: see "A monitor on the eGPU's own
ports" in the [README](../README.md). If it is still black, send
`xgm-egpu desktop status` and `ls /sys/class/drm` taken while the eGPU is on.

---

## The whole laptop crashes while a monitor is on the eGPU

In display mode the desktop draws on the eGPU's screen. If the eGPU's PCIe link drops while it does
(`pciehp: Slot(0): Link Down` in the kernel log), the NVIDIA driver removes the card while the desktop
is still using its framebuffers, and the kernel panics: `connector HDMI-A-2 leaked`, then a
`drm_framebuffer_free` BUG, then `Kernel panic - not syncing: Fatal exception`. This happened on the
reference machine on 2026-12-19 (NVIDIA 620 open modules, the eGPU's first run in a new case), eight
minutes into a clean run. In render mode the same drop usually takes only the game with it, so stay
in render mode until a link has proven itself.

The panic is the consequence; the real question is why the link dropped. No AER errors in the minutes
before it points at power or a connector rather than a marginal signal (`xgm-egpu link` shows the
counters).

Reading what happened:

- The panic screen's QR code holds the kernel's last messages, which the journal never gets (it stops
  writing at the panic). Scan it with a phone and open the link: panic.archlinux.org decodes it in the
  browser.
- `journalctl -b -1 -k` (or `-2`, if the laptop rebooted twice) has everything up to the drop.
- `go` arms the EFI pstore backend for the run, so the kernel also writes the crash into the firmware.
  CachyOS (and other kernels built with `CONFIG_EFI_VARS_PSTORE_DEFAULT_DISABLE=y`) switches that
  backend off again at boot, so those dumps are never read back or cleared. They pile up until the
  firmware's space is full, and the next crash logs `pstore: backend (efi_pstore) writing error (-28)`
  and saves almost nothing. To have them collected at every boot, add `efi_pstore.pstore_disable=0` to
  the kernel command line and run `sudo systemctl enable systemd-pstore`: each crash then lands in
  `/var/lib/systemd/pstore/` and the firmware copy is cleared.

The old dumps are files under `/sys/firmware/efi/efivars/` named `dump-type0-...`. Copy them first if
you want them (with `cat`: `cp` fails on that filesystem), then clear them:

```sh
sudo sh -c 'cd /sys/firmware/efi/efivars && for f in dump-type0-*-cfc8fc79-be2e-4ddc-97f0-9f98bfe298a0; do chattr -i "$f"; rm "$f"; done'
```

`cfc8fc79-be2e-4ddc-97f0-9f98bfe298a0` is Linux's crash-dump ID; nothing else in the firmware uses it.
Never delete other EFI variables.

---

## A game runs on the laptop's iGPU, or does not start with `prime-run`

With render offload, a program uses the eGPU only if it asks for it. Proton
games (DXVK, VKD3D) and most Vulkan programs pick the NVIDIA card by themselves;
OpenGL programs use the laptop's iGPU unless started with `prime-run`. That is
why an OpenGL benchmark can show iGPU numbers (about 30 fps in FurMark at
1080p on a 2023 X13) while its Vulkan mode shows the eGPU's.

If a Steam game does not start at all with `prime-run %command%` but starts
with empty launch options, check `which prime-run`: it comes from the
`nvidia-prime` package, and when it is missing Steam fails silently. Without
it, the same thing by hand:

```sh
__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only %command%
```

Shown on the laptop's screen, every frame travels back over the link to the
iGPU, so a monitor plugged into the eGPU is faster for the same game (Vulkan
on an RTX 5070 behind a 2023 X13: 175 fps on the laptop screen, about 280 with
a monitor on the eGPU; two users on the osy Discord). See the README's display
mode.

---

## On Windows (for people who arrive from the osy Discord)

This repo is about Linux, but the same docks come up here. What we have seen:

- **XGMDriver is all you need.** XGMActivator is outdated; osy replaced it with
  XGMDriver in release 0.5. Use the latest installer and pick the right vendor:
  installers before 0.5.1 swapped the AMD and NVIDIA choices.
- **Lite board on a ROG Ally:** in one case (2026-10-21) the lanes only switched once
  the board's USB-C link was plugged in and the XGM cable replugged with Windows
  running. The Lite cannot tell which way round that USB-C plug is, so if the
  cable LED stays white after activating, flip it over.
- **The LED:** white = cable connected and host on, red = PCIe lanes switched.
- **Error 43:** the egpu.io *nvidia-error43-fixer* (1.1.3, Feb 2021, still the
  latest) lives in [its forum thread](https://egpu.io/forums/expresscard-mpcie-m-2-adapters/script-nvidia-error43-fixer/),
  behind a free login; the short link in osy's README is dead. Run it as
  administrator after the NVIDIA driver, and again after every driver update.
  Many setups never need it.
- **Games on the internal GPU:** Settings → System → Display → Graphics, set the
  game (or the default) to High performance; or plug the monitor into the
  eGPU.

---

## Nothing above matches

Collect this and open an issue:

```sh
xgm-egpu status
uname -r
lspci -nn
sudo dmesg | grep -iE 'asus|nvidia|pcieport|nvrm|xid|acpi' | tail -60
cat /sys/class/dmi/id/product_name
```

Note that `kernel.dmesg_restrict=1` on many distros means every diagnostic from
the driver is invisible without `sudo`. A silent failure is usually a readable
one with the right privileges.
