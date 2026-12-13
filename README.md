# PerPetro XIAO — Voice-Controlled Quadruped Robot

PerPetro XIAO is a compact, 3D-printed quadruped robot built around the Seeed Studio **XIAO ESP32S3 Sense**. It understands spoken English commands entirely on-device (ESP-Skainet: WakeNet + MultiNet7) — no cloud, no app, no Wi-Fi — and answers with more than twenty animated movements: sitting, lying down, stretching, walking, turning, waving, dancing and more.

> **Flash it from your browser:** open the **[PerPetro-Xiao Web Flasher](https://gttealainctorw.github.io/Perpetro-Xiao/)** in Chrome or Edge, plug in the XIAO and click *Connect & install*. Nothing to download.

<img width="1310" height="1201" alt="PerPetro XIAO robot" src="https://github.com/user-attachments/assets/77abca19-3e70-4f05-8071-66625f3b2e0b" />

## Demo

<p align="center">
  <a href="media/perpetro-demo.mp4"><img src="media/perpetro-demo.gif" width="288" alt="PerPetro XIAO responding to voice commands"></a>
</p>

<p align="center"><a href="media/perpetro-demo.mp4">Watch the full video with sound (MP4)</a></p>

---

## Table of Contents

- [Features](#features)
- [Talking to the Robot](#talking-to-the-robot)
- [Supported Commands](#supported-commands)
- [Hardware](#hardware)
- [Assembly](#assembly)
- [Firmware](#firmware)
- [Flash from the Browser](#flash-from-the-browser)
- [Getting Started (Build & Flash)](#getting-started-build--flash)
- [Serial Console](#serial-console)
- [Troubleshooting](#troubleshooting)
- [Known Issues & Roadmap](#known-issues--roadmap)
- [Documentation](#documentation)
- [License](#license)

---

## Features

- **Offline voice control** — wake word "Jarvis" + 58 English phrases for 24 actions, recognised on the ESP32-S3
- **Smooth motion** — 50 Hz motion engine with exact timing and minimum-jerk interpolation
- **Precise legs** — 0.1° servo resolution, per-leg calibration and soft limits stored in flash
- **Safe transitions** — the robot checks its posture before every command and gets up carefully; "stop" interrupts any movement
- **Continuous gaits** — walking, walking back and turning driven by a central pattern generator
- **"I heard you" feedback** — raises its left paw and turns on the LED when it hears "Jarvis"
- **Tunable without rebuilding** — serial console for tests, calibration and voice settings
- **Fully wireless** — 3.7 V LiPo battery with an on-board charger
- **One-click install** — [web flasher](https://gttealainctorw.github.io/Perpetro-Xiao/): flash the latest firmware from Chrome or Edge, no tools needed
- **Open source** — ESP-IDF firmware, 3D models and documentation

---

## Talking to the Robot

1. Say **"Jarvis"**.
2. The robot **raises its left front paw** and the XIAO user LED turns on: it is listening.
3. Say a command, for example **"sit down"**.

The robot keeps listening while it moves and for **8 seconds** after each movement, so you can chain commands without repeating "Jarvis". When the LED turns off, say "Jarvis" again.

While a movement is running, **only "stop" is accepted**. Any other command is ignored — never queued and executed late.

**Tips for reliable recognition**

- Wait for the paw / LED before giving the command, then speak at a normal pace.
- Stay within about 1 m, with the microphone facing you.
- Avoid loud environments.
- If a phrase is not recognised, try one of its alternatives below.

---

## Supported Commands

Several phrases trigger the same action, which makes recognition much more reliable than a single fixed phrase.

### Basics

| Action | Say any of | What it does |
| ------ | ---------- | ------------ |
| **Stop** | "stop", "stop it", "freeze" | Aborts the current movement and stands up carefully |
| Stand | "stand up", "get up" | Returns to standing |
| Sit | "sit down", "sit", "take a seat" | Sits, shifting its weight first |
| Lie down | "lie down", "lay down" | Lies flat, slowly |
| Sleep | "go to sleep", "good night" | Lies down and releases the servos |
| Stretch | "stretch", "stretch out" | Front stretch, then rear stretch |
| Good boy | "good boy", "good dog", "good job" | Wags its rear legs like a tail |

### Moving around

| Action | Say any of | What it does |
| ------ | ---------- | ------------ |
| Walk | "walk", "walk forward", "go forward", "come here" | Walks forward with a continuous gait |
| Walk back | "go back", "back up", "move back" | Walks backwards |
| Turn left | "turn left", "go left" | Turns in place to the left |
| Turn right | "turn right", "go right" | Turns in place to the right |
| Spin | "spin around", "turn around" | Turns all the way around, then wags |

### Tricks & fun

| Action | Say any of | What it does |
| ------ | ---------- | ------------ |
| Hello | "say hello", "hello", "say hi" | Waves its front-left paw |
| Paw | "shake hands", "give me your paw", "give me five" | Offers its front-left paw |
| Bow | "bow", "take a bow" | Play bow with a little wag |
| Wiggle | "wiggle", "do a wiggle" | Twists its body |
| Dance | "dance", "lets dance", "dance for me" | Full choreographed routine |
| Party | "party time", "lets party" | Second dance: bounce, twist, waves with both paws, head-bang, tail wag, "ta-da" |
| Push-ups | "push ups", "do push ups", "work out" | Five push-ups with the front legs |
| Happy | "be happy", "are you happy" | Quick happy bounce with a tail wag |
| Play dead | "play dead", "bang bang" | Drops flat and twitches a leg (stays down) |
| Scratch | "scratch your ear", "are you itchy" | Scratches with its back-right leg |
| March | "march", "march in place" | Marches in place |
| Rock | "rock and roll", "head bang" | Head-bang, rear-bang, see-saw, "ta-da" |

The phrases live in [`main/commands.c`](en_speech_commands_recognition_F/main/commands.c) — see [Changing the voice commands](#changing-the-voice-commands).

---

## Hardware

### Main components

| Component | Details |
| --------- | ------- |
| Microcontroller | Seeed Studio XIAO ESP32S3 **Sense** (8 MB flash, 8 MB PSRAM, PDM microphone) |
| Servos | 4 × MG90S (180°) |
| Battery | 3.7 V 1000 mAh LiPo |
| Power module | 5 V boost converter + LiPo charger |
| Power switch | Slide switch |
| Feet | Rubber feet or electrical tape |

### Pin connections

| Servo | Position | XIAO pin |
| ----- | -------- | -------- |
| FL | Front left | D2 (GPIO 3) |
| FR | Front right | D3 (GPIO 4) |
| BL | Back left | D4 (GPIO 5) |
| BR | Back right | D5 (GPIO 6) |

The servo signal wires go directly to the pins above. The XIAO user LED (GPIO 21) shows the listening state.

> **Important:** servo power (5 V) and GND must come from the boost module, **not** from the XIAO's 3V3 pin.

Free pins for expansions: **D0 (GPIO 1)** and **D1 (GPIO 2)** — for example, an IMU on I²C (see [Roadmap](#known-issues--roadmap)).

### Circuit diagram

<img width="1661" height="947" alt="Circuit diagram" src="https://github.com/user-attachments/assets/81a867fc-00f0-48e1-ac6b-921877af6a7b" />
<img width="1002" height="597" alt="Wiring detail" src="https://github.com/user-attachments/assets/7d5e633a-ca36-4b26-8e79-937408eb1a53" />

### Screw list

| Item | Qty | Used for | Comment |
| ---- | --- | -------- | ------- |
| M2 × 6 mm | 6 | Lower/upper body, power switch, ears | Can be longer, not shorter |
| M2 × 10 mm | 2 | Charging module | Can be longer, not shorter |
| M2 × 4 mm | 8 | PCB and PCB base | Exact size recommended |
| M2 nuts | 4 | Switch, charging module, optional extra ear support | The charging module's lower screw does not need a nut |
| M2.5 × 8 mm | 1 | Servo horn | The screws supplied with the servos are too short for the legs |

A small assortment of M2 screws (3, 4, 5, 6, 8 and 10 mm) is very useful during assembly and adjustment.

> **Mechanical compatibility:** before assembling, check that the components you bought fit the 3D-printed parts, screw sizes and mounting tolerances. Small differences between manufacturers may need minor adjustments.

---

## Assembly

### General recommendations

- Test every servo before assembly.
- **Centre every servo (90°) before attaching the legs** — flash the firmware and run `pose 90 90 90 90` from the serial console.
- Route the cables before closing the body, and keep battery wires away from moving joints.
- Tighten screws gently: printed plastic strips easily.
- Test the firmware before the final assembly.

### Balance: mount the battery forward and low

The battery is the heaviest part of the robot. **Mount it as far forward (towards the XIAO / head end) and as low as possible.** If the centre of mass sits towards the back, the robot tips over backwards when it gets up from sitting or stretches its front legs.

Quick check before powering on: hold the robot with two fingers under the middle of the body, halfway between the front and rear legs. It should stay level or tip slightly forward. If it tips backwards, move the battery further forward.

### Perfboard (recommended)

A perforated PCB makes the internal wiring much cleaner and more reliable:

- Female headers for the XIAO ESP32S3
- 3-pin headers for each servo (easy replacement)
- Shared 5 V and GND rails, with a suitable wire gauge for servo current
- A connector between the power switch, boost module, battery and servo lines
- **A 470–1000 µF capacitor on the servo rail**, close to the connectors

Poor power routing causes unstable servos, ESP32 resets (brownouts) and electrical noise that hurts voice recognition. Always follow the circuit diagram.

---

## Firmware

| | |
| --- | --- |
| Framework | ESP-IDF **v5.3.1** |
| Speech | ESP-SR 2.4 — WakeNet9 "Jarvis" + MultiNet7 English |
| Motion | 50 Hz engine, minimum-jerk interpolation, central-pattern-generator gaits |
| Settings | Stored in flash (NVS), editable from the serial console |

### How the firmware is organised

All paths are relative to `en_speech_commands_recognition_F/`.

| File | Role |
| ---- | ---- |
| `main/main.c` | Boot: settings, LED, servos, motion, voice, console |
| `main/motion.c` | Motion task with an exact 20 ms period (one servo frame), posture detection, safe transitions, stop |
| `main/animations.c` | Keyframe animations (sit, lie, stretch, dance, hello, bow, ...) |
| `main/gait.c` | Continuous gaits: walk, walk back, turn left/right |
| `main/servo_hal.c` | LEDC output in microseconds (≈0.1° resolution), per-leg calibration and soft limits |
| `main/voice.c` | Microphone → DC filter → AFE → wake word → MultiNet7, LED, listening window |
| `main/commands.c` | Command list and voice phrases |
| `main/settings.c` | Calibration and tuning stored in NVS |
| `main/console_cmds.c` | Serial console for tests and calibration |

### Leg angle convention

Every pose is written as `{FL, FR, BL, BR}` in degrees:

| Angle | Front legs | Rear legs |
| ----- | ---------- | --------- |
| 90° | Straight down | Straight down |
| > 90° | Foot forward | Foot backward |
| < 90° | Foot backward (under the chest) | Foot forward (under the belly) |

In short: **above 90° the foot moves away from the body centre.** Soft limits keep every leg between 5° and 175° by default.

### Safe transitions between commands

- **One command at a time.** While a movement runs, only "stop" is accepted; nothing is queued.
- **Posture first.** Before every movement the robot checks whether it is standing, sitting or lying, and returns to standing with a slow, dedicated sequence (speed limited by `careful_dps`, 90°/s by default).
- **Getting up from sitting** is the sit-down sequence in reverse: front feet slightly under the chest, then the rear rises slowly in two steps (nose slightly down), then the final stand.
- **Rear feet never forward under load.** The rear feet stay at or behind vertical in every pose, and the nose never rises before the rear — both made the robot flip backwards in testing.
- **Torque is held** after every movement while standing or sitting. If it were released, the body would sag and the next command would snap the legs back at full speed. Torque is only released when lying down (`idle_detach_ms`) and after `sleep`.
- **Settle pause.** After each movement the robot waits `settle_ms` before accepting a new command.

---

## Flash from the Browser

The quickest way to install or update the firmware — no ESP-IDF, drivers or downloads:

1. Open **[https://gttealainctorw.github.io/Perpetro-Xiao/](https://gttealainctorw.github.io/Perpetro-Xiao/)** in **Google Chrome** or **Microsoft Edge** on a computer (the browser must support Web Serial; Firefox and Safari do not).
2. Connect the XIAO with a USB-C **data** cable and close any serial monitor that has the port open.
3. Click **Connect & install**, pick the board (*USB JTAG/serial debug unit*) and choose **Install PerPetro-Xiao**.
4. Leave **Erase device** unticked to keep your leg calibration; tick it for a completely clean install.
5. When it finishes, the board restarts: say **"Jarvis"**, then a command.

If the board is not listed, hold **BOOT** while plugging in the cable and try again. The same page has **Logs & console** to watch the serial output and type console commands.

The page lives in [`web/`](web). On every push to `main`, GitHub Actions builds the firmware, assembles the page with [`tools/make_web_flasher.py`](tools/make_web_flasher.py) and publishes it to GitHub Pages, so it always offers the latest `main`. Each binary is written at its own address, so the NVS settings partition is not touched. To preview it locally after `idf.py build`:

```powershell
python tools\make_web_flasher.py en_speech_commands_recognition_F\build _site
python -m http.server -d _site 8000
```

Then open `http://localhost:8000` (Web Serial needs `https` or `localhost`).

---

## Getting Started (Build & Flash)

Build the firmware yourself if you want to change it.

### Requirements

- **ESP-IDF v5.3.1** for Windows — [official installer](https://dl.espressif.com/dl/esp-idf/?idf=5.3.1) (recommended install path: `C:\Espressif`)
- XIAO ESP32S3 Sense
- A USB-C cable **with data lines** (charge-only cables will not work)
- Internet access for the first build (ESP-SR is downloaded from the Espressif Component Registry)

### 1. Get the code

```powershell
git clone https://github.com/gttealainctorw/Perpetro-Xiao.git
```

Or download the ZIP from GitHub and extract it somewhere with a short path.

### 2. Open the ESP-IDF terminal

Open **"ESP-IDF 5.3 PowerShell"** from the Start menu — not a regular PowerShell — and go to the firmware folder:

```powershell
cd Perpetro-Xiao\en_speech_commands_recognition_F
```

### 3. Build

```powershell
idf.py build
```

The target (ESP32-S3), flash size, partitions and speech models are already set in `sdkconfig.defaults`; no `menuconfig` is needed. The build should finish with `Project build complete.` and no warnings.

### 4. Flash and open the monitor

Connect the XIAO, find its COM port in Device Manager (for example `COM11`), then:

```powershell
idf.py -p COM11 flash monitor
```

Expected output:

```text
----- ready: say "Jarvis", then a command -----
>>> WAKE WORD (volume ...) - listening
  TOP 1: id=1 (sit) prob=...
I (...) motion: >> sit (from stand)
```

Exit the monitor with **Ctrl + ]**. Type `help` in the monitor to use the serial console.

### Changing the voice commands

Edit the phrase table in `main/commands.c` (lower-case English; several phrases per action are allowed), then build and flash again. At boot, the log lists the active phrases and reports any phrase the model cannot use as `phrase rejected by the model`.

---

## Serial Console

Open the XIAO's USB port with any serial terminal (`idf.py monitor`, PuTTY, ...) or with the helper script, which does not reset the board:

```powershell
python tools/perpetro_cli.py COM9 "play sit" -w 6    # send commands, show the log for 6 s
python tools/perpetro_cli.py COM9                    # interactive
```

| Command | What it does |
| ------- | ------------ |
| `play <name>` | Run a movement: `goodboy sit lie stretch walk dance stand back left right hello shake bow wiggle sleep party pushups happy playdead scratch march rock spin ack` |
| `stop` | Abort and stand up carefully |
| `pose <fl> <fr> <bl> <br>` | Move carefully to a pose (degrees, see [Leg angle convention](#leg-angle-convention)) |
| `status` | Posture, pose, pulse widths, voice state, microphone level |
| `mic [s]` | Microphone level (RMS, peak, DC) once per second |
| `cfg` | Show all settings |
| `set <key> <value>` | Change a setting (applies immediately unless marked "reboot") |
| `save` / `defaults` | Store settings in flash / restore defaults |
| `reboot` | Restart the board |

### Calibrating the legs

1. `pose 90 90 90 90` — every leg should point straight down.
2. If a leg is off, adjust its centre pulse, e.g. `set center_fl 1520`, then run `pose 90 90 90 90` again (about 11 µs per degree).
3. `save` — the calibration survives reboots.

### Useful settings

| Key | Default | Meaning |
| --- | ------- | ------- |
| `center_fl` … `center_br` | 1500 | Centre pulse of each leg (µs) |
| `min_xx` / `max_xx` | 5 / 175 | Soft limits of each leg (degrees) |
| `careful_dps` | 90 | Maximum speed of safe transitions (°/s) |
| `settle_ms` | 300 | Pause after each movement |
| `idle_detach_ms` | 1500 | Release torque after this idle time **when lying down** (0 = always hold) |
| `gait_type` | 0 | 0 = crawl, 1 = diagonal trot |
| `gait_dir` | 1 | Set to −1 if "walk" goes backwards on your build |
| `gait_freq` / `gait_amp` | 1.0 / 1.0 | Gait speed (cycles/s) and amplitude scale |
| `walk_cycles` / `turn_cycles` | 8 / 5 | Length of walks and turns |
| `mic_gain` | 1.0 | Microphone gain (reboot) |
| `wake_aggr` | 1 | 1 = more sensitive wake word (reboot) |
| `min_prob` / `stop_prob` | 0 | Minimum confidence for commands / for "stop" while moving |
| `listen_ms` | 8000 | Listening window after "Jarvis" or after each movement |
| `wake_ack` | 1 | Gesture on "Jarvis": 0 = none, 1 = raise left paw, 2 = nod |

---

## Troubleshooting

### "waiting for download"

```text
boot:0x23 (DOWNLOAD(USB/UART0))
waiting for download
```

The ESP32-S3 started in bootloader mode instead of running the firmware.

1. Run `idf.py -p COMx flash monitor` — this usually forces a correct reboot.
2. If it persists: unplug USB, hold **BOOT**, plug USB in, wait 2 s, release **BOOT**, press **RESET** once.
3. Make sure nothing is connected to GPIO 0: if it is pulled to GND at boot, the chip always enters download mode.

### "Failed to connect to ESP32" / device not found

- Use a USB cable with data lines.
- Check the COM port in Device Manager (or run `mode`) and pass it explicitly: `idf.py -p COM11 flash`.

### "Access denied" / port busy

Close any other program using the port (Arduino Serial Monitor, VS Code serial monitor, PuTTY, another `idf.py monitor`) and try again.

### Build failed (`ninja failed`)

```powershell
idf.py fullclean
idf.py build
```

### "Python was not found"

Use the **ESP-IDF 5.3 PowerShell**, not a regular PowerShell.

### The robot tips over backwards

The centre of mass is too far back — see [Balance](#balance-mount-the-battery-forward-and-low).

### Voice commands are not recognised

- Wait for the paw / LED before speaking.
- Run `mic 5` while speaking: your voice should be clearly above the quiet-room level. If it is too low, try `set mic_gain 2` and reboot.
- Make sure servo power is stable (see [Perfboard](#perfboard-recommended)): supply noise reaches the microphone.

---

## Known Issues & Roadmap

- **Tipping backwards** when getting up from sitting and in "stretch" on builds whose battery sits towards the back. Moving the battery forward and low is the recommended fix; the motion sequences were already reworked to be as stable as possible.
- **Walk / back / turn / spin** have not yet been validated on the floor with the reworked gait. If "walk" goes backwards, use `set gait_dir -1`.
- **Planned: IMU feedback** (e.g. MPU-6050 on D0/D1). The robot would measure its body tilt, stop and correct a movement that starts tipping, and know its real posture instead of assuming it.

---

## Documentation

- [`docs/TECHNICAL_ANALYSIS.md`](docs/TECHNICAL_ANALYSIS.md) — audit of the original firmware, the rework, hardware test findings and open issues
- [`DOCUMENTATION/TechnicalReportPerPetroXIAO_EN.pdf`](DOCUMENTATION/TechnicalReportPerPetroXIAO_EN.pdf) — technical report in English, updated for firmware v2.0 (design, electronics, firmware, energy, validation)
- [`DOCUMENTATION/TechnicalReportPerPetroXIAO.pdf`](DOCUMENTATION/TechnicalReportPerPetroXIAO.pdf) — original technical report in Spanish (firmware v1.0)
- [`DOCUMENTATION/Requirements_List_Perpetro.xlsx`](DOCUMENTATION/Requirements_List_Perpetro.xlsx) ([PDF](DOCUMENTATION/Requirements_List_Perpetro.xlsx.pdf)) — component list
- [`3D/`](3D) — STL files for printing

> The original technical report describes the first firmware version; where it differs from this README (commands, motion engine, timing), this README and `docs/TECHNICAL_ANALYSIS.md` are up to date.

---

## A Final Word

Don't expect everything to work perfectly on the first day. Robotics, electronics and embedded firmware take patience, iteration and continuous learning — mistakes, redesigns, debugging sessions and surprises are all part of the engineering process.

Take your time to understand each subsystem, try different solutions, learn from failures instead of avoiding them, and favour consistency over speed. The goal is not only to finish the robot, but to understand how and why it works.

---

## License

This project is released under the [MIT License](LICENSE). Feel free to use, modify and distribute it with proper attribution.
