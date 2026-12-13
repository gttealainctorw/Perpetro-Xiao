# PerPetro XIAO — Voice Controlled Quadruped Robot

PerPetro XIAO is a compact quadruped robot powered by the Seeed Studio XIAO ESP32S3 Sense and ESP-Skainet speech recognition.
The robot responds to voice commands and performs multiple animated movements including walking, stretching, sitting, dancing, and posture transitions.

<img width="1310" height="1201" alt="robot" src="https://github.com/user-attachments/assets/77abca19-3e70-4f05-8071-66625f3b2e0b" />

# Demo

<p align="center">
  <a href="media/perpetro-demo.mp4"><img src="media/perpetro-demo.gif" width="288" alt="PerPetro XIAO responding to voice commands"></a>
</p>

<p align="center"><a href="media/perpetro-demo.mp4">Watch the full video with sound (MP4)</a></p>

---

# Features

* Voice-controlled quadruped robot
* ESP-Skainet speech recognition
* Fully wireless operation
* Compact and lightweight design
* Animated movement routines
* Custom 3D printed structure
* Open-source ESP-IDF firmware

---

# Wake Word & Voice Commands

The robot activates with the wake word:

```text
JARVIS
```

When it hears it, the robot **raises its left front paw** and the XIAO user LED turns on: that is the moment to say a command.
The robot then **keeps listening** while it moves and for 8 s after each movement, so you can chain commands without repeating "Jarvis".
When the LED turns off, say "Jarvis" again.

While a movement is running, **only "stop" is accepted**: any other command is ignored (never queued and executed late).

---

# Voice Recognition Recommendations

* Wait for the raised paw / LED after "Jarvis", then speak at a normal pace
* Keep the robot within ~1 m and the microphone facing you
* Avoid loud environments
* If a phrase is not recognised, try one of its alternatives below

Recognition uses **MultiNet7** (English, plain-text commands). Several phrases map to the same action, which makes recognition much more reliable than a single fixed phrase.

---

# Supported Commands

| Action | Say any of | Movement |
| ------ | ---------- | -------- |
| Good boy | "good boy", "good dog", "good job" | Rear-leg wag |
| Sit | "sit down", "sit", "take a seat" | Sit with weight shift |
| Lie down | "lie down", "lay down" | Slow lie flat |
| Stretch | "stretch", "stretch out" | Front then rear stretch |
| Walk | "walk", "walk forward", "go forward", "come here" | Walk forward (continuous gait) |
| Dance | "dance", "lets dance", "dance for me" | Full choreographed routine |
| **Stop** | "stop", "stop it", "freeze" | Abort and stand up carefully |
| Stand | "stand up", "get up" | Return to standing |
| Walk back | "go back", "back up", "move back" | Walk backwards |
| Turn left | "turn left", "go left" | Turn in place to the left |
| Turn right | "turn right", "go right" | Turn in place to the right |
| Hello | "say hello", "hello", "say hi" | Waves the front-left paw |
| Paw | "shake hands", "give me your paw", "give me five" | Offers the front-left paw |
| Bow | "bow", "take a bow" | Play bow with a little wag |
| Wiggle | "wiggle", "do a wiggle" | Body twist |
| Sleep | "go to sleep", "good night" | Lies down and releases the servos |
| Party | "party time", "lets party" | Second dance: bounce, twist, waves with both paws, head-bang, tail wag, ta-da |
| Push-ups | "push ups", "do push ups", "work out" | Five push-ups with the front legs |
| Happy | "be happy", "are you happy" | Quick happy bounce with tail wag |
| Play dead | "play dead", "bang bang" | Drops flat and twitches a leg (stays down) |
| Scratch | "scratch your ear", "are you itchy" | Scratches with the back-right leg |
| March | "march", "march in place" | Marches in place |
| Rock | "rock and roll", "head bang" | Head-bang, rear-bang, see-saw, ta-da |
| Spin | "spin around", "turn around" | Turns around in place, then wags |

Phrases live in [`main/commands.c`](en_speech_commands_recognition_F/main/commands.c).

---

# Hardware

## Main Components

| Component       | Details                       |
| --------------- | ----------------------------- |
| Microcontroller | Seeed XIAO ESP32S3 Sense      |
| Servos          | 4x MG90S 180°                 |
| Battery         | 3.7V LiPo                     |
| Power Module    | 5V Boost + LiPo charger       |
| Leg Tips        | Rubber feet / electrical tape |

---

# Servo Connections

| Servo | Position    | XIAO GPIO   |
| ----- | ----------- | ----------- |
| FL    | Front Left  | D2 (GPIO 3) |
| FR    | Front Right | D3 (GPIO 4) |
| BL    | Back Left   | D4 (GPIO 5) |
| BR    | Back Right  | D5 (GPIO 6) |

All servo signal wires connect directly to the GPIO pins listed above.

IMPORTANT:

Servo power and GND must be connected to the external boost module, NOT directly to the XIAO ESP32S3.

---

# Mechanical Compatibility

IMPORTANT:

Before assembly, verify that all purchased electronic components are mechanically compatible with:

* the 3D printed parts
* screw dimensions
* mounting tolerances

Small dimensional differences between manufacturers may require minor adjustments.

---

# Screw List

| Item       | Quantity | Description                                         | Comment                                                        |
| ---------- | -------- | --------------------------------------------------- | -------------------------------------------------------------- |
| M2 x 6mm   | 6        | Attach lower and upper body, power switch, and ears | Can be longer, but not shorter                                 |
| M2 x 10mm  | 2        | Charge module mounting                              | Can be longer, but not shorter                                 |
| M2 x 4mm   | 8        | PCB and PCB base mounting                           | Exact size recommended                                         |
| M2 Nuts    | 4        | Used with M2 screws                                 | Used for switch, charge module, and optional extra ear support |
| M2.5 x 8mm | 1        | Servo arm screw                                     | Default screws are too short for the legs                      |

Recommendation:

Keeping a small assortment of M2 screws in:

* 3mm
* 4mm
* 5mm
* 6mm
* 8mm
* 10mm

is highly recommended during assembly and adjustment.

Note:

The lower screw of the charging module does not necessarily require a nut.

---

# Circuit Diagram

<img width="1661" height="947" alt="Circuit" src="https://github.com/user-attachments/assets/81a867fc-00f0-48e1-ac6b-921877af6a7b" />
<img width="1002" height="597" alt="image" src="https://github.com/user-attachments/assets/7d5e633a-ca36-4b26-8e79-937408eb1a53" />


---

# Documentation

Additional technical information can be found inside:

```text
DOCUMENTATION/
```

Important files:

* `Requirements_List_PerPetro.xlsx`
* `Requirements_List_PerPetro.pdf`
* `TechnicalReportPerPetroXIAO.pdf`

These documents include:

* complete component lists
* electrical information
* assembly references
* design details
* technical explanations

---

# Assembly Recommendations

* Test all servos before assembly
* Verify servo center position before mounting legs
* Route cables before closing the body
* Use thread-safe screw pressure on printed parts
* Avoid overtightening screws
* Keep battery wires away from moving joints
* Test firmware before final assembly

---
# Additional Assembly Recommendation

Using a perforated PCB (perfboard) is highly recommended, as it can significantly simplify the internal wiring and overall assembly of the robot.

A perfboard allows you to:

* Create cleaner and more reliable electrical connections
* Mount the XIAO ESP32S3 more securely
* Add servo headers/connectors for easier servo installation and replacement
* Distribute power more efficiently between the boost module and servos
* Integrate the power switch directly into the main wiring layout
* Reduce loose cables inside the robot body
* Improve maintenance and future modifications

Recommended implementation:

* Use female headers for the XIAO ESP32S3
* Use 3-pin servo headers/connectors for each servo
* Create shared power rails for 5V and GND
* Use proper wire gauge for servo power distribution
* Add a connector between the power switch, boost module, battery, and servo power lines

IMPORTANT:

All electrical connections should always follow the provided circuit diagram and power distribution scheme.

Improper power routing may cause:

* unstable servo behavior
* ESP32 resets
* brownout issues
* electrical noise affecting voice recognition

Careful cable management and stable power connections greatly improve the robot’s reliability and overall performance.

---

# Firmware

The project uses:

* ESP-IDF v5.3.1
* ESP-SR 2.4 (WakeNet9 "Jarvis" + MultiNet7 English)
* A 50 Hz motion engine with minimum-jerk interpolation

## How the firmware is organised

| File | Role |
| ---- | ---- |
| `main/motion.c` | Motion task with an exact 20 ms period (one servo frame), posture-aware safe transitions, stop |
| `main/animations.c` | Keyframe animations (sit, lie, stretch, dance, hello, bow, ...) |
| `main/gait.c` | Continuous gaits (central pattern generator): walk, back, turn left/right |
| `main/servo_hal.c` | LEDC output in microseconds (0.1 deg resolution), per-leg calibration and soft limits |
| `main/voice.c` | Microphone -> AFE -> wake word -> MultiNet7, LED, listening window |
| `main/commands.c` | Command list and voice phrases |
| `main/settings.c` | Calibration and tuning stored in flash (NVS) |
| `main/console_cmds.c` | Serial console for tests and calibration |

## Safe transitions between commands

Before every movement the robot looks at its current posture (standing, sitting, lying, other) and returns to a stand **slowly and one leg pair at a time** (speed limited by `careful_dps`, 90 deg/s by default), so it no longer jumps or tips backwards when it goes from one command to another. From sitting it gets up with the sit-down sequence in reverse: front feet a little back under the chest, then the rear rises slowly in two steps (nose slightly down), then the final stand. From lying it lifts the rear part way, brings the front feet under the chest, then stands. Stretching the front legs forward does not help: on this robot (heavy at the back) the front then stays in the air. The robot is heavy at the back, so the rear feet are kept at or behind vertical in every pose (lie, sleep, play dead, stretch, bow, dances, tail wag) and the nose never rises before the rear: both made it flip over backwards on the real robot. The servos keep holding their position after every movement while the robot stands or sits: if the torque is released the body sags, and when the next command re-grabs the legs they snap back at full speed (this kick also flipped it). Torque is released only when lying down (`idle_detach_ms`) and after `sleep`. When sitting, the rear feet are splayed backward and the weight is on the rear, so lifting the hips straight away flips it over backwards (checked on video). From lying flat it uses a dedicated get-up sequence. The same chest-down, rear-first rule is used whenever the rear legs must come back a lot from splayed backward. After each movement it pauses (`settle_ms`) before accepting a new command.

## Serial console (tests & calibration)

Open the XIAO USB port with any serial terminal (`idf.py monitor`, PuTTY...) or the helper script:

```powershell
python tools/perpetro_cli.py COM9 "play sit" -w 6
python tools/perpetro_cli.py COM9          # interactive
```

| Command | What it does |
| ------- | ------------ |
| `play <name>` | Run a movement: `goodboy sit lie stretch walk dance stand back left right hello shake bow wiggle sleep party pushups happy playdead scratch march rock spin ack` |
| `stop` | Abort and stand up carefully |
| `pose <fl> <fr> <bl> <br>` | Move carefully to a pose (degrees, 90 = straight down, >90 = foot forward) |
| `status` | Posture, pose, pulse widths, voice state, microphone level |
| `mic [s]` | Microphone level every second |
| `cfg` / `set <key> <value>` / `save` / `defaults` | Show / change / store settings |

### Calibrating the legs

1. `pose 90 90 90 90` — every leg should point straight down.
2. If a leg is off, adjust its centre pulse, e.g. `set center_fl 1520` then `pose 90 90 90 90` again (about 11 us per degree).
3. `save` — calibration survives reboots.

Other useful settings: `gait_dir -1` if "walk" goes backwards on your build, `gait_type 1` for a diagonal trot, `gait_freq`, `gait_amp`, `careful_dps`, `mic_gain`, `min_prob`, `listen_ms`, `wake_ack` (0 = no gesture, 1 = raise left paw, 2 = nod).

---

# XIAO ESP32S3 Speech Commands Firmware Guide

## Requirements

Before starting, install the following:

### 1. Install ESP-IDF v5.3.1

Install:

* ESP-IDF v5.3.1
* ESP-IDF Tools Installer
* Python environment
* Xtensa toolchain

Official installer:

https://dl.espressif.com/dl/esp-idf/?idf=5.3.1

Recommended installation path:

```text
C:\Espressif
```

---

## 2. Required Hardware

* XIAO ESP32S3 / XIAO ESP32S3 Sense
* USB-C cable with DATA support
* Windows PC

IMPORTANT:

Some USB cables are power-only and will NOT work for flashing.

---

# Project Setup

Extract the project folder somewhere simple, for example:

```text
C:\Users\YourName\Downloads\en_speech_commands_recognition_F
```

---

# Open ESP-IDF PowerShell

Open:

```text
ESP-IDF 5.3 PowerShell
```

NOT regular PowerShell.

---

# Navigate to the Project

```powershell
cd "C:\Users\YourName\Downloads\en_speech_commands_recognition_F"
```

---

# Build the Firmware

Run:

```powershell
idf.py build
```

Expected result:

```text
Project build complete.
```

---

# Connect the ESP32S3

Connect the XIAO ESP32S3 using USB-C.

Check the COM port in Device Manager.

Example:

```text
COM11
```

---

# Flash the Firmware

Run:

```powershell
idf.py flash
```

Expected result:

```text
Hash of data verified.
Hard resetting via RTS pin...
Done
```

---

# Open Serial Monitor

Run:

```powershell
idf.py monitor
```

Expected output:

```text
----- ready: say "Jarvis", then a command -----
>>> WAKE WORD (volume ...) - listening
  TOP 1: id=1 (sit) prob=...
I (...) motion: >> sit (from stand)
```

Type `help` in the monitor to use the serial console.

---

# Exit Serial Monitor

Press:

```text
Ctrl + ]
```

---

# Flash + Monitor Together

Recommended command:

```powershell
idf.py flash monitor
```

This:

* flashes firmware
* reboots automatically
* opens serial monitor

---

# Changing Speech Commands

Edit the phrase table in `main/commands.c` (lower-case English, several phrases per action are allowed), then:

```powershell
idf.py build
idf.py flash
```

At boot the serial log lists the active phrases; any phrase the model cannot use is reported as `phrase rejected by the model`.

---

# Common Errors and Solutions

---

# ERROR — "waiting for download"

Example:

```text
boot:0x23 (DOWNLOAD(USB/UART0))
waiting for download
```

## Cause

The ESP32 entered bootloader/download mode instead of running firmware.

## Solution

### Method 1

1. Disconnect USB
2. Hold BOOT button
3. Connect USB
4. Wait 2 seconds
5. Release BOOT
6. Press RESET once

Then run:

```powershell
idf.py monitor
```

---

### Method 2

Run:

```powershell
idf.py flash monitor
```

This usually forces a correct reboot.

---

### Method 3

Check GPIO0 connections.

IMPORTANT:

If GPIO0 is connected to GND during boot, the ESP32 ALWAYS enters download mode.

Disconnect anything connected to GPIO0.

---

# ERROR — Device Not Found

Example:

```text
Failed to connect to ESP32
```

## Solutions

### Check USB Cable

Use a DATA USB cable.

---

### Check COM Port

List serial ports:

```powershell
mode
```

or check Device Manager.

---

### Specify COM Port Manually

Example:

```powershell
idf.py -p COM11 flash
```

---

# ERROR — Permission Denied / Port Busy

Example:

```text
Access denied
Port is busy
```

## Solution

Close:

* Arduino IDE Serial Monitor
* VS Code Serial Monitor
* Putty
* Other terminal programs

Then retry.

---

# ERROR — Build Failed

Example:

```text
ninja failed
```

## Solutions

Clean build files:

```powershell
idf.py fullclean
```

Then rebuild:

```powershell
idf.py build
```

---

# ERROR — Python Environment Problems

Example:

```text
Python was not found
```

## Solution

Always use:

```text
ESP-IDF PowerShell
```

NOT normal PowerShell.

---

# Recommended Workflow

```powershell
idf.py build
idf.py flash monitor
```

This is the easiest and most reliable workflow.

---

# Notes

* First boot may take several seconds.
* Speech recognition works best in quiet environments.
* Use simple English commands.
* Avoid very short or difficult-to-pronounce words.
* Keep microphone close during testing.
---

# Final Recommendation

Do not rush the process or expect everything to work perfectly in a single day. Robotics, embedded systems, electronics, and firmware development require patience, iteration, and continuous learning.

Mistakes, redesigns, debugging sessions, and unexpected problems are all part of the engineering process.

If you truly want to grow in this field:

* take your time understanding each subsystem
* experiment with different solutions
* learn from failures instead of avoiding them
* focus on consistency rather than speed

Every small improvement builds real experience.

The goal is not only to finish the robot, but to understand how and why it works.

---
# License

This project is released under the MIT License.

Feel free to use, modify, and distribute the project with proper attribution.


