# ExtremeNative — 2015 Classic Engine Reimplementation (v0.24.0)

A from-scratch **C++17 / OpenGL ES 3 / Bullet Physics** native Android engine reimplementation of the classic **2015 Extreme Car Driving Simulator** (*Comeback Edition*). Built without Unity, Mono/C#, Google Ads, or in-app purchases — bringing 2015 nostalgia back to modern Android devices with **120 Hz LAN Multiplayer** and all vehicles unlocked.

> **Tip:** Replace this line with a 5–10 second gameplay GIF or a link to your YouTube showcase video.

---

## Key Features
* **Native ARM64 & ARMv7a Engine:** Runs smoothly on modern Android devices (including 16 KiB page-size aligned `arm64-v8a` builds) where the original 32-bit 2015 APK no longer installs or launches.
* **Zero-Lag 120 Hz LAN Multiplayer:** Client-authoritative local physics (`0 ms` input lag) paired with 120 Hz UDP state sync, dead-reckoning smoothing, and deterministic host-seeded NPC traffic.
* **Pure 2015 Experience:** Zero Google Ads, zero analytics SDKs, no currency grind — every vehicle is unlocked from the start.
* **Reverse-Engineered Driving Feel:** Bullet Physics 3D chassis & independent 4-wheel suspension, Ackermann steering, ABS/TC/ESP slip handling, body deformation damage, and original traffic routes.
* **Automated Test Suite:** Includes dedicated unit and fidelity tests covering controls, rigid-body physics, multiplayer lobby state, and touch input (`tests/`).

---

## Download & Install
Pre-built APKs (`arm64-v8a` & `armeabi-v7a`) are available on the **[Releases](../../releases)** page.

1. Download the APK matching your device architecture (most modern phones use `arm64-v8a`).
2. Install the APK on your Android device.
3. Open **Garage** to pick any car and paint color, or jump straight into **Drive** / **Multiplayer**.

---

## Playing Multiplayer (LAN & Over the Internet)
Multiplayer runs directly over **LAN** — no central server required and zero server downtime.

* **Same Wi-Fi / Mobile Hotspot:** One player opens **Multiplayer → HOST**; other players open **Multiplayer → JOIN**, enter the host's IPv4 address, and wait for **START**.
* **Playing With Friends in Different Cities:** Install a free virtual LAN app such as **ZeroTier** or **Tailscale** on both phones, join the same virtual network, and connect using the host's virtual IP address.

---

## Building From Source
This repository contains **only the open-source engine code, shaders, build scripts, and tests**. To package a playable APK locally, extract the assets from your own legally obtained copy of the original 2015 game using the importer scripts in `tools/`:

```bash
pip install -r tools/requirements-import.txt
python3 tools/import_assets.py <path-to-original-2015-assets>
python3 tools/build_android.py
```

### Host Build & Tests
```bash
cmake -S . -B build/host -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host --parallel
ctest --test-dir build/host --output-on-failure
```

---

## Architecture & Documentation
* **Core & Simulation:** `src/core.cpp`, `src/physics.cpp`, `src/damage.cpp`
* **Renderer:** Custom OpenGL ES 3 pipeline (`src/renderer.cpp`, `assets/world.vert`, `assets/world.frag`)
* **Networking:** 120 Hz LAN sync protocol (`src/network.cpp`, `src/server_main.cpp`)
* **Fidelity Notes:** See [`FIDELITY.md`](FIDELITY.md) for reverse-engineering notes and behavior parity with the 2015 build.
* **Version History:** Full changelogs from `0.3` to `0.24` are archived in [`docs/changelogs/`](docs/changelogs/).

---

## Legal & Assets Disclaimer
This project is an independent, non-commercial, clean-room engine reimplementation created for educational and preservation purposes. Original copyrighted game assets (3D models, textures, audio files, icons, and map binaries) are **intentionally excluded** from this repository.
