# obs-stuff

My OBS Studio plugins.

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
   git clone git@github.com:wierdbytes/obs-stuff.git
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
