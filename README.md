# Computer Watch

A local, Linux-native, read-only system monitoring application written in pure C (GTK+ 3 & Cairo) with a minimalist early-2000s desktop utility aesthetic.

> *Computer Watch is a project by yunusemrevurgun.com, part of his Penguin Apps collection*

## Highlights

- **Pure C & Ultra-Lightweight**: Compiles to a ~100 KB native binary with minimal CPU and memory overhead.
- **100% Read-Only & Ephemeral**: Reads live telemetry strictly from `/proc`, `/sys`, `statvfs`, and `getifaddrs`. Keeps a rolling 2-minute in-memory buffer for live graphs and trends, and saves nothing to disk when closed.
- **Dummy-Friendly & Expert-Useful**: Toggleable plain-English **Guide** banners explain what every subsystem does right alongside exact kernel, scheduler, thermal, PCI/DRM, and network metrics.
- **8 Visual Dashboards**:
  1. **Overview** — System health verdict, live CPU oscilloscope, RAM donut gauge, GPU/Disk/Battery LED meters, Network/VPN & OS summary.
  2. **Processor** — 2-minute CPU oscilloscope, per-thread live activity bar grid with 0–100% scale, clock speeds, package temperature, load averages, context switches, and interrupts.
  3. **Memory** — Live RAM & Swap oscilloscope, fill donut, active/cache/swap LED meters, available vs. reclaimable cache explanation.
  4. **Graphics & Screen** — Live GPU load oscilloscope, VRAM usage, GPU temperature & power draw, and physical DRM display connectors (`eDP`, `HDMI`, `DP`).
  5. **Storage** — Live disk read/write MB/s oscilloscope, physical SSD/HDD drive inventory, and per-partition capacity LED bars.
  6. **Network & VPN** — Live RX/TX throughput oscilloscope, automatic VPN tunnel detection (`tailscale`, `wg`, `tun`, `ppp`), proxy environment detection, Wi-Fi signal strength (dBm / %), Ethernet link speed, and interface overview.
  7. **Power & Thermals** — Battery charge donut, factory health/wear meter, wattage/voltage/cycles, 2-column hardware temperature sensor grid, and cooling fan RPMs.
  8. **Input & Devices** — Live inventory of keyboards, touchpads, TrackPoints, mice, audio inputs, and connected USB peripherals.

## Build & Run

Requires `gcc`, `make`, and `libgtk-3-dev` (`pkg-config --cflags --libs gtk+-3.0`).

```bash
./run.sh
```

Or build and install the native desktop launcher entry (`~/.local/share/applications/computer-watch.desktop`):

```bash
make
make install-desktop
```

Run unit & live-collector tests:

```bash
make test
```
