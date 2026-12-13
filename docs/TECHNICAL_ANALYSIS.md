# PerPetro XIAO — Technical Analysis and Firmware Rework

**Repository:** `gttealainctorw/Perpetro-Xiao`
**Baseline audited:** commit `742085a` (original firmware)
**Scope:** firmware (`en_speech_commands_recognition_F/`), ESP-IDF / ESP-SR configuration, documentation, and tests on the real robot.
**Goals:** (1) smoother and more precise movements, (2) voice recognition that works on the first try, (3) new movements, (4) safe transitions between commands.

This document has three parts:

1. **Audit of the original firmware** — what was wrong and why it mattered.
2. **What was changed** — the new architecture and how each finding was addressed.
3. **Findings on the real robot** — what hardware testing revealed, and the issues that are still open.

Severity: 🔴 critical (something does not work or behaves differently from the documentation) · 🟠 high · 🟡 medium · 🟢 low (cleanup).

---

## 1. Summary

| # | Finding | Severity | Area | Status |
|---|---|---|---|---|
| V1 | The **"walk" command did not exist**: command ID 4 was configured as `KcM hmR` ("come here") | 🔴 | Voice | ✅ Fixed |
| M1 | `FREERTOS_HZ=100` + `ease_to` with a fixed 20 steps: **150 ms moves were instantaneous jumps**, and 250/300/350 ms moves all took 210 ms | 🔴 | Motion | ✅ Fixed |
| V2 | **Two wake words loaded** (`Jarvis` and `Hi Jolly`) | 🟠 | Voice | ✅ Fixed |
| V3 | **No "I'm listening" feedback** (the XIAO has no speaker), so users spoke too early | 🟠 | Voice | ✅ Fixed |
| V4 | 5-deep command queue: commands said during an animation **ran later, out of sync**; no "stop" | 🟠 | Voice / Motion | ✅ Fixed |
| M2 | Integer angles (1° ≈ 11 µs) and no per-servo calibration: **±5–10° mismatch** between legs | 🟠 | Precision | ✅ Fixed |
| M3 | Extreme 0°/180° poses (500/2500 µs pulses): servos hit their mechanical end stops, buzz and draw stall current | 🟠 | Motion / Power | ✅ Fixed |
| M4 | The walk chained segments that **stopped at zero speed** every few hundred ms: jerky gait | 🟠 | Motion | ✅ Fixed |
| M5 | "Good boy" wrote servo angles directly, **without interpolation** (30–40° jumps) | 🟡 | Motion | ✅ Fixed |
| C1 | `sdkconfig.defaults*` **did not match the XIAO** (16 MB flash, "Hi ESP", Korvo board by default) | 🟠 | Reproducibility | ✅ Fixed |
| C2 | `-w` in CMake **hid every compiler warning** | 🟡 | Quality | ✅ Fixed |
| C3 | ~3.5 MB of unused audio headers and example code | 🟢 | Cleanup | ✅ Fixed |
| D1 | README and technical report did not match the code | 🟡 | Docs | ✅ Fixed |
| H1 | **PDM microphone DC offset** (~−28 dBFS, 40 dB above the real noise floor) | 🟠 | Voice | ✅ Fixed (found on hardware) |
| H2 | **Releasing servo torque while standing or sitting**: the next command snapped the legs back at full speed and threw the robot over | 🔴 | Motion | ✅ Fixed (found on hardware) |
| H3 | **Rear-leg angle convention was documented backwards** | 🟠 | Motion | ✅ Fixed (found on hardware) |
| H4 | **The robot tips over backwards** when getting up from sitting and in "stretch": centre of mass too far back | 🔴 | Mechanics | ⚠️ **Open** — see §5 |

---

## 2. Audit of the original firmware

### 2.1 Motion — smoothness and precision

#### M1 🔴 `ease_to` timing was broken by the FreeRTOS tick

```c
// servo.c (original)
int steps = 20;
for (int i = 0; i <= steps; i++) { ... delay_ms(duration_ms / steps); }
// delay_ms -> vTaskDelay(pdMS_TO_TICKS(ms)), with CONFIG_FREERTOS_HZ=100 (10 ms tick)
```

`pdMS_TO_TICKS` truncates to multiples of 10 ms. With 21 iterations:

| Requested duration | ms per step | Ticks | Actual duration |
|---|---|---|---|
| 150 ms | 7 | **0** | **≈ 0 ms (instant jump)** |
| 250 ms | 12 | 1 | 210 ms |
| 300 ms | 15 | 1 | 210 ms |
| 350 ms | 17 | 1 | 210 ms |
| 500 ms | 25 | 2 | 420 ms |
| 700 ms | 35 | 3 | 630 ms |

Consequences:

- The "bounce" and "settle" of **Sit down** (150 ms) were hits, not transitions.
- **Walk** steps (250 ms) and the **Dance** swagger (350 ms) lasted exactly the same; the designed rhythm did not exist.
- `vTaskDelay(1)` wakes at the next tick, not 10 ms later, adding 0–10 ms of jitter per step.
- A servo only reads a new pulse every **20 ms** (50 Hz). Updating faster is useless, and 20 fixed steps in 150 ms asks for 7 ms per step.

#### M2 🟠 Angular resolution and calibration

- `servo_set_angle(int degrees)` quantised to 1° ≈ 11 µs, while 14-bit LEDC at 50 Hz offers **1.22 µs (~0.1°)**.
- `(int)` truncation towards zero biased the motion differently depending on direction.
- **No per-servo trim.** MG90S centres vary by ±5–10°, and the horn spline adds up to ~8°. The only way to compensate was editing every pose.

#### M3 🟠 Mechanical and pulse limits

- Pulse range 500–2500 µs in code, 500–2400 µs in the technical report.
- **Lie down** and **Dance** commanded `{180, 180, 0, 0}`. On many MG90S this pushes against the internal end stop: buzzing, stall current (~0.7–1.2 A per servo) and heating.
- Clamping existed only as 0–180°, with no per-leg limits.

#### M4 🟠 Stop-and-go gait

`anim_walk` chained four `ease_to` calls per cycle. Each one ends at zero velocity, so every leg **stopped four times per cycle**. Front and rear pairs also moved alternately (a bound), which rocks a 1-DOF-per-leg body back and forth.

#### M5 🟡 Smoothstep instead of minimum-jerk

Smoothstep (3t² − 2t³) has non-zero acceleration at both ends: a step in acceleration when starting and stopping. The quintic **minimum-jerk** profile (10t³ − 15t⁴ + 6t⁵) has zero velocity *and* acceleration at both ends, at negligible cost. It is the standard for point-to-point robot trajectories.

#### M6 🟡 "Good boy" without interpolation

```c
set_bl(wag_angles[i]); set_br(180 - wag_angles[i]); delay_ms(wag_times[i]);
```

30–40° jumps written straight to the servos.

#### M7 🟡 "Overshoot" poses that weren't, and contradictory direction comments

- Sit down: `110 → 120 → 135` is monotonic; there is no bounce.
- Comments contradicted each other: `servo.c` said "lower = forward sweep", while `anim_stretch` said "front legs reach forward (low angle = forward)" but used 160. The reference frame of each leg needed to be defined in one place (see H3).

#### M8 🟡 Holding torque and pose state

- Every animation ended with `pwm_off_all()`: no torque. The robot's weight could move the legs, so the "current pose" no longer matched reality (this turned out to be critical, see H2).
- `reset_to_neutral()` at the start of **every** animation added ~650 ms of latency, and there was no real pose state.

#### M9 🟡 Power and electrical noise

All four servos started at the same instant on every transition, summing current peaks, dipping the 5 V rail and injecting noise into the microphone. **Hardware recommendation:** a 470–1000 µF electrolytic capacitor on the servo rail, close to the connectors.

### 2.2 Voice — "hear me the first time"

#### V1 🔴 "Walk" was not configured

`CONFIG_EN_SPEECH_COMMAND_ID4="KcM hmR"` ("come here"), while the README and the report said `WeK`. In practice, **saying "walk" did nothing, and saying "come here" made the robot walk.**

#### V2 🟠 Two wake words loaded

Both `CONFIG_SR_WN_WN9_JARVIS_TTS` and `CONFIG_SR_WN_WN9_HIJOLLY_TTS2` were enabled, and building the original firmware confirmed that **both models were packed** into `srmodels.bin`. The second one only added false activations and used flash and RAM.

#### V3 🟠 No "I'm listening" feedback

The XIAO has no speaker, so the wake-up tone never played (`bsp_audio_play` returned `ESP_FAIL`). Users did not know when to speak — a very common cause of "it didn't understand me the first time".

#### V4 🟠 Late commands and no interruption

`xQueueCreate(5, sizeof(int))` plus a servo task blocked for up to ~15 s (Dance): everything recognised meanwhile **ran later, in a row**. There was no "stop".

#### V5 🟠 Phonetic MultiNet5 instead of MultiNet7

Commands were hand-written phonemes (`SgT DtN`) for `MULTINET5_SINGLE_RECOGNITION_QUANT8`. **MultiNet7 (`mn7_en`)** takes plain English, is more accurate, and fits in the XIAO's 8 MB PSRAM. With ESP-SR 2.4 the `menuconfig` command list only exists for MN5, so MN7 commands must be added in code — which also keeps them versioned and readable.

#### V6 🟡 Gain, AGC and AFE mode not used

`afe_linear_gain`, AGC, the WakeNet detection mode and `set_det_threshold()` were all left at defaults, with no way to tune them without rebuilding.

#### V7 🟡 Listening window expired during animations

`multinet->create(mn_name, 6000)`: by the end of a long animation the 6 s window had expired, and "Jarvis" had to be repeated.

#### V8 🟡 Servo self-noise

The servos are centimetres from the microphone. While moving, only "stop" should be accepted; everything else should be discarded, not queued.

#### V9 🟢 Minor

- `feed_Task` ignored the `esp_err_t` from `esp_get_feed_data`.
- `CMD_*` were magic numbers in `main.c`, disconnected from the configuration.

### 2.3 Build and repository

| # | Finding | Action |
|---|---|---|
| C1 🟠 | `sdkconfig.defaults.esp32s3` asked for **16 MB flash**, `WN9_HIESP` and MN5; `Kconfig.projbuild` defaulted to the **Korvo-1** board. Anyone deleting `sdkconfig` got firmware that does not boot on the XIAO (8 MB). | Single `sdkconfig.defaults` for the XIAO; XIAO as the only board. |
| C2 🟡 | `component_compile_options(-w)` | Removed; the firmware builds with **zero warnings**. |
| C3 🟢 | 33 `me_*.h` headers (~3.5 MB of source), `speech_commands_action.c`, `led_strip`: Espressif example code unused on the XIAO. | Removed. |
| C4 🟢 | Leftovers: `sdkconfig.old`, `idf_component.yml.bak`, `Kconfig.projbuild.new`. | Removed, `.gitignore` added. |
| C5 🟢 | `-Og` (debug) optimisation. | `-O2` (performance), more CPU headroom for the AFE. |
| C6 🟢 | A board path longer than 260 characters: **cloning failed on Windows** without `core.longpaths`. | Unused boards removed. |
| C7 🟢 | No CI. | GitHub Action building every PR with ESP-IDF 5.3.1. |

### 2.4 Documentation vs. code (original)

| Topic | README / report | Code |
|---|---|---|
| Walk command | `WeK` | `KcM hmR` ("come here") |
| Pulse range | 500–2400 µs | 500–2500 µs |
| Cores | Audio on core 0, motion on core 1 | `detect` on 1; `feed` **and** `servo` on 0 |
| "Exact 50 Hz" PWM updates | Deterministic | 0–10 ms tick jitter |
| Pose state machine | "Evaluates the current configuration" | Always `reset_to_neutral()` |
| Battery life | 90 min (text) / ≈45 min (table) | — |
| Wake word | Only "Jarvis" | Jarvis + Hi Jolly |

---

## 3. What was changed

### 3.1 Firmware architecture

```
main/
  main.c          boot only
  settings.c      calibration and tuning stored in NVS, editable from the console
  servo_hal.c     LEDC output in float microseconds, per-leg centre / scale / soft limits
  motion.c        50 Hz motion task: exact timing, minimum-jerk, keyframes, abort, safe transitions
  animations.c    keyframe animations (data tables, not repeated code)
  gait.c          continuous gaits (central pattern generator): walk, back, turn left/right
  commands.c      command enum + phrase table (several phrases per action)
  voice.c         PDM mic -> DC blocker -> AFE -> WakeNet "Jarvis" -> MultiNet7
  status_led.c    XIAO user LED (listening / command accepted)
  console_cmds.c  serial console: play, stop, pose, status, mic, cfg, set, save
```

### 3.2 Motion

- **Exact timing:** `FREERTOS_HZ=1000`, a 50 Hz loop with `xTaskDelayUntil` (one servo frame every 20 ms, no drift). Progress is computed from `esp_timer`, so durations are exact even if a frame is missed. Measured on the robot: *sit* 2780 ms, exactly as designed.
- **Minimum-jerk** interpolation for every keyframe.
- **Sub-degree output:** float microseconds (1.22 µs ≈ 0.1° resolution).
- **Per-leg calibration** (`center_xx`, `uspd_xx`) and **soft limits** (5–175° by default, plus a 450–2550 µs hard clamp), stored in NVS and adjustable from the serial console without rebuilding.
- **Gaits as a central pattern generator:** continuous piecewise-cosine leg trajectories with a stance phase, per-leg phase offsets and an amplitude ramp in and out. Two gaits: crawl and diagonal trot. Back and turns are phase / direction changes of the same generator.
- **Animations are data:** a new movement is a table of `{pose, duration, hold}` keyframes.

### 3.3 Safe transitions (the "it does something else or falls backwards" problem)

- **Queue of one** with `xQueueOverwrite`: while a movement runs, **only "stop" is accepted**; any other command is ignored, never queued or executed late.
- **"Stop"** sets an abort flag checked every 20 ms; the robot then returns to standing carefully.
- **Posture-aware start:** each command first detects the current posture (stand, sit, lie, other) and returns to standing with a dedicated, slow sequence.
- **Speed-limited "careful" moves** (`careful_dps`, 90°/s by default), one leg pair at a time when the change is large.
- **Settle pause** (`settle_ms`) after every movement before a new command is accepted.

### 3.4 Voice

- **MultiNet7** with plain-English phrases added in code: **58 phrases for 24 actions**, several phrases per action, all accepted by the model at boot.
- **Only "Jarvis"** is loaded (WakeNet9, `DET_MODE_95` by default — more sensitive).
- **"I heard you" feedback:** the LED turns on and the robot **raises its left front paw** (`wake_ack`).
- **Conversation mode:** the listening window stays open while moving and for `listen_ms` (8 s) after each action, so commands can be chained without repeating "Jarvis".
- **Tunable without rebuilding:** `mic_gain`, `wake_aggr`, `mn_thr`, `min_prob`, `stop_prob`, `listen_ms`.
- **Microphone meter** (`mic` console command): RMS, peak and DC level per second.

### 3.5 New movements

stop, stand, walk back, turn left, turn right, hello, shake (paw), bow, wiggle, sleep, and the "fun" set: party (second dance), push-ups, happy, play dead, scratch, march, rock, spin.

---

## 4. Findings on the real robot

These were only visible on the hardware (XIAO on COM9, console tests and videos recorded by the owner).

### H1 🟠 PDM microphone DC offset

The microphone meter showed RMS ≈ peak ≈ −28 dBFS in a quiet room: a **constant DC offset**, 40 dB above the real noise floor (−67 to −72 dBFS). The ESP32-S3 has no hardware high-pass filter for PDM input. A single-pole software DC blocker (`y = x − x₋₁ + 0.995·y₋₁`, ~12 Hz) now runs before the AFE. After the fix: RMS −67 to −72 dBFS, peak −54 to −60 dBFS. The owner confirmed the robot hears well.

### H2 🔴 Releasing torque while standing or sitting

Both the original firmware and the first rework released servo torque after each movement (to save battery and reduce noise). Standing or sitting, the body — heavy at the back — then **sags**. When the next command arrives, the servos snap back to the last commanded pose **at full speed**, and that kick threw the robot over. This matches the original complaint exactly: *"after each movement, when I give it another instruction, it goes backwards"*.

**Fix:** torque is held after every movement while standing or sitting; it is released only when lying down (`idle_detach_ms`) and after `sleep`.

### H3 🟠 Rear-leg angle convention was backwards

The code assumed "> 90° = foot forward" for every leg. Frame-by-frame analysis of the owner's video showed that for the **rear** legs, > 90° moves the foot **backwards**. The real convention is:

| Angle | Front legs | Rear legs |
|---|---|---|
| 90° | straight down | straight down |
| > 90° | foot forward | foot backward |
| < 90° | foot backward (under the chest) | foot forward (under the belly) |

In other words, **> 90° moves the foot away from the body centre**. Several poses put the rear feet forward of vertical (lying 5°, getting up from lying 60°, stretch 30°, bow 70–80°, "ta-da" 70°, dance 60°). All of them were corrected so the rear feet stay at or behind vertical, and `servo_hal.h` documents the real convention.

### H4 🔴 The robot tips over backwards (open)

The owner's two videos show the cause clearly:

- **Video 1:** while sitting, the rear feet are splayed backwards and the weight sits on the rear. When the front legs stretched forward, the front end **stayed in the air**; lifting the rear then rotated the robot nose-up and it flipped over.
- **Video 2:** with the "chest down first" sequence, the front legs again ended up in the air and the robot finished leaning on its back end.

The battery (1000 mAh LiPo) and boards sit high and towards the back, so the **centre of mass is behind the middle of the body**. Any move that raises the front or reaches the front legs forward pushes it behind the rear feet. Nine different get-up sequences were tried; none can fully compensate for a centre of mass in the wrong place. The current firmware gets up with the sit-down sequence in reverse (front feet under the chest, rear rises slowly, nose slightly down), which is the most stable option found so far.

---

## 5. Open issues and next steps

| Priority | Item | Notes |
|---|---|---|
| 1 | **Move the battery forward and lower** | Free and probably the root fix for H4. Target: holding the robot with two fingers under the middle of the body, it should balance level or tip slightly forward. Then re-test *sit → good boy*, *stretch* and *lie → stand*. |
| 2 | **Add an IMU** (e.g. MPU-6050) | SDA → D0 (GPIO1), SCL → D1 (GPIO2), 3V3, GND — both pins are free. The firmware would measure body pitch at 100 Hz, stop and correct a move that starts tipping, and know the real posture instead of assuming it. Servo-angle feedback would not help: the MG90S has no position output, and the legs do reach their targets — it is the body that tips. |
| 3 | **Floor tests of walk / back / turn / spin** | Not yet validated on the floor. If "walk" goes backwards, `set gait_dir -1`. |
| 4 | **Leg calibration** | `pose 90 90 90 90`, then adjust `center_xx` until every leg is vertical, then `save`. |
| 5 | **Holding-torque trade-off** | Holding torque while idle costs battery and may cause servo hum near the microphone. Once the balance is fixed, releasing torque could be reconsidered with a slow re-grab. |
| 6 | **Servo rail capacitor** | 470–1000 µF near the servo connectors, to reduce supply dips and microphone noise. |

---

## 6. Verification

- **Baseline** (`742085a`): builds with ESP-IDF 5.3.1 + ESP-SR 2.4 (app 0xB29A0 B; `srmodels.bin` included both wake words).
- **Reworked firmware:** builds with **zero warnings**; app ≈ 1.4 MB (32 % of the 2 MB partition free); `srmodels.bin` 3.34 MB in a 5168 KB partition (`mn7_en`, `wn9_jarvis_tts`, `vadnet1_medium`). CI builds every PR.
- **On the robot:** boot OK (8 MB PSRAM, only Jarvis, all 58 phrases active); every stationary movement runs to completion with the designed timing; a command sent during a movement is rejected; "stop" during *dance* returns to standing; *sleep* lies down and releases the servos; the paw goes up on "Jarvis"; the owner confirmed voice recognition works well.
- **Not yet validated:** getting up without tipping (H4), walking and turning on the floor, leg calibration.
