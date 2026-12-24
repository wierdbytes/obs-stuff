# obs-stuff

My OBS Studio plugins for Linux on Apple Silicon:

- [system-monitor](#system-monitor): CPU and GPU load in the status bar and a dock;
- [v4l2m2m](#v4l2m2m): hardware H.264 and HEVC encoding, a patched copy of
  obs-v4l2m2m.

The OBS setup that uses them is in
[dotfiles](https://github.com/wierdbytes/dotfiles/tree/master/home/dot_config/obs-studio).

## system-monitor

The current load, temperature and load history of the CPU and the GPU, drawn
like the graphs in btop. Apple Silicon on Linux only. It is shown in two places:

- the status bar, between the recording time and OBS's own CPU usage; each of the
  two can be hidden in **Tools -> CPU / GPU in Status Bar**;
- a dock with larger graphs, turned on in **Docks -> CPU / GPU**.

OBS has no API for its status bar, so the plugin looks for the frame named
`cpuFrame` in it. If an OBS update renames that, the indicators move to the
right end of the bar; fix the name in `src/plugin.cpp`.

| Value | Source |
| --- | --- |
| CPU load | `/proc/stat`, all cores together |
| CPU temperature | hwmon `macsmc_soc_die`, the sensor btop picks |
| GPU load | `busy_ns` in `/sys/class/drm/card*/device/agx_stats`, as in btop |
| GPU temperature | `temperature_raw / temperature_scale / 64` in `agx_stats` |

On an M1 btop shows the SoC temperature for the GPU too; this shows the GPU's own.
A value that cannot be read is shown as `--`.

### Install

Needs Arch Linux on Apple Silicon with OBS 31 or later, installed as a package
(not Flatpak), and a kernel that reports GPU statistics, such as `linux-aurora`:
`cat /sys/class/drm/card*/device/agx_stats` prints them. Without that file the
GPU is shown as `--`.

Do not build while streaming. The build loads every core, and twice the
MacBook's camera stopped sending frames to OBS just as one started.

1. Install what the build needs (`simde` is for the libobs headers):

   ```bash
   sudo pacman -S --needed git base-devel cmake qt6-base obs-studio simde
   ```

2. Get the source, build and install. No root needed: the script runs the tests
   and installs into `~/.config/obs-studio/plugins/obs-system-monitor`.

   ```bash
   git clone https://github.com/wierdbytes/obs-stuff.git
   cd obs-stuff
   system-monitor/install.sh
   ```

3. Restart OBS. The status bar shows the CPU and the GPU at once; the loads are
   `--` for the first two seconds. Turn the dock on in **Docks -> CPU / GPU**.

If nothing appears, check that **Tools -> Plugin Manager** lists System Monitor
as enabled, and look for `obs-system-monitor` in **Help -> Log Files**.

To update, run `git pull` and `system-monitor/install.sh`, then restart OBS. To
uninstall, close OBS and run:

```bash
rm -r ~/.config/obs-studio/plugins/obs-system-monitor
```

### Try a change

Do not test with a second OBS and another `XDG_CONFIG_HOME`: `global.ini` holds
absolute paths, so a copied one still opens and writes the real scenes and
profile. Mount a copy without scenes over the real folder instead (`bwrap` is in
the `bubblewrap` package):

```bash
cd system-monitor
cmake -B build && cmake --build build --parallel
mkdir -p /tmp/obs-copy
cp ~/.config/obs-studio/{global,user}.ini /tmp/obs-copy/
cmake --install build --prefix /tmp/obs-copy/plugins
bwrap --dev-bind / / --bind /tmp/obs-copy ~/.config/obs-studio obs --multi
```

## v4l2m2m

Hardware H.264 and HEVC encoders, through FFmpeg's V4L2 M2M wrapper. The plugin
is written by the [Aurora](https://github.com/aurora-silicon/fedora-aurora/tree/main/packages/obs-v4l2m2m)
project and licensed under GPL-2.0-or-later (`v4l2m2m/COPYING`). This copy is
from commit `5599872718a325824a37b059ba964d43d5904f2b`, with one change of
2026-12-22 in `obs-v4l2m2m.c`: it selects constant bitrate. Without that the
Apple encoder runs at constant quality and ignores the bitrate set in OBS. To see
the change alone, run `git show 47e0fc7`.

It needs a kernel with a working encoder driver (`apple-ave` on Apple Silicon).
Without one the plugin loads, but adds no encoders.

```bash
sudo pacman -S --needed base-devel ffmpeg obs-studio simde
v4l2m2m/install.sh
```

Restart OBS and choose **V4L2 M2M H.264 (Hardware)** in **Settings -> Output**,
with **Output Mode: Advanced**; Simple mode does not list it. When a stream or a
recording starts, the OBS log must have the line `rate control: CBR`.

Rebuild it after a major update of OBS or FFmpeg. To take a newer upstream
version, copy its files over `v4l2m2m/` and apply the change again:
`git show 47e0fc7 | git apply -3`.
