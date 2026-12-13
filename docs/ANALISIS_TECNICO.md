# PerPetro‑XIAO — Auditoría técnica del repositorio

**Repositorio:** `gttealainctorw/Perpetro-Xiao` (commit `742085a`)
**Alcance:** firmware (`en_speech_commands_recognition_F/`), configuración ESP‑IDF/ESP‑SR, documentación (README y reporte técnico).
**Objetivos pedidos:** (1) movimientos más suaves y precisos, (2) reconocimiento de voz que funcione "a la primera", (3) movimientos nuevos.

La severidad va de 🔴 crítica (algo no funciona o se comporta distinto a lo documentado) a 🟢 baja (limpieza).

---

## 0. Resumen ejecutivo

| # | Hallazgo | Severidad | Afecta |
|---|---|---|---|
| V1 | El comando **"Walk" no existe** en el firmware: el ID 4 está configurado como `KcM hmR` ("come here"), no `WeK` | 🔴 | Voz |
| M1 | `FREERTOS_HZ=100` + `ease_to` con 20 pasos fijos: **los movimientos de 150 ms son saltos instantáneos** y 250/300/350 ms duran lo mismo (210 ms) | 🔴 | Movimiento |
| V2 | **Dos palabras de activación cargadas** (`Jarvis` y `Hi Jolly`) | 🟠 | Voz |
| V3 | El robot **no da ninguna señal** de que está escuchando (no hay bocina; `bsp_audio_play` es un TODO), así que el usuario habla antes de tiempo | 🟠 | Voz |
| V4 | Cola de 5 comandos: lo que se dice durante una animación **se ejecuta después, desfasado**; no hay "stop" | 🟠 | Voz/Movimiento |
| M2 | Ángulos enteros (1° ≈ 11 µs) y sin calibración por servo: **imprecisión de ±5–10°** entre patas | 🟠 | Precisión |
| M3 | Movimientos extremos a 0°/180° (pulso 500/2500 µs) → **riesgo de que el servo llegue al tope mecánico**, zumbe y consuma corriente de bloqueo | 🟠 | Movimiento/Energía |
| M4 | La marcha encadena segmentos que **paran en cero en cada punto** (arranque‑frenado) → caminar a tirones | 🟠 | Movimiento |
| M5 | "Good boy" usa `set_bl/set_br` directos **sin interpolar** (saltos de 30–40°) | 🟡 | Movimiento |
| C1 | `sdkconfig.defaults*` **no corresponde al XIAO** (16 MB flash, palabra "Hi ESP", placa Korvo por defecto) | 🟠 | Reproducibilidad |
| C2 | `-w` en CMake **oculta todas las advertencias** del compilador | 🟡 | Calidad |
| C3 | ~3.5 MB de cabeceras de audio y `speech_commands_action.c` del ejemplo original, sin uso en el XIAO | 🟢 | Limpieza |
| D1 | README y reporte técnico no coinciden con el código (núcleos, rango de pulso, "Walk", autonomía 45 vs 90 min) | 🟡 | Documentación |

---

## 1. Movimiento — suavidad y precisión

### M1 🔴 La temporización de `ease_to` está rota por el tick de FreeRTOS

```c
// servo.c
int steps = 20;
for (int i = 0; i <= steps; i++) { ... delay_ms(duration_ms / steps); }
// delay_ms → vTaskDelay(pdMS_TO_TICKS(ms)), con CONFIG_FREERTOS_HZ=100 (tick = 10 ms)
```

`pdMS_TO_TICKS` trunca a múltiplos de 10 ms. Con 21 iteraciones:

| Duración pedida | ms/paso | Ticks | Duración real |
|---|---|---|---|
| 150 ms | 7 | **0** | **≈0 ms (salto instantáneo)** |
| 250 ms | 12 | 1 | 210 ms |
| 300 ms | 15 | 1 | 210 ms |
| 350 ms | 17 | 1 | 210 ms |
| 500 ms | 25 | 2 | 420 ms |
| 700 ms | 35 | 3 | 630 ms |

Consecuencias directas:
- El "bounce" y el "settle" de **Sit down** (150 ms) son golpes, no transiciones: justo lo que el reporte dice evitar.
- Los pasos de **Walk** (250 ms) y el **swagger** de **Dance** (350 ms) duran igual; el ritmo diseñado no existe.
- `vTaskDelay(1)` despierta en el siguiente tick, no 10 ms después: hay *jitter* de 0–10 ms por paso.
- El servo solo lee un pulso nuevo cada **20 ms** (50 Hz); actualizar más rápido no sirve, y 20 pasos fijos en 150 ms es pedir 7 ms por paso.

**Solución propuesta:**
1. `CONFIG_FREERTOS_HZ=1000`.
2. Un **motor de movimiento a 50 Hz** con `vTaskDelayUntil` (periodo fijo de 20 ms, sin deriva). Cada tick calcula `t = (ahora − inicio) / duración` con `esp_timer_get_time()`, así la duración es exacta aunque se pierda un ciclo.
3. El número de pasos se deduce de la duración (`duración / 20 ms`), no se fija en 20.

### M2 🟠 Resolución angular y calibración

- `servo_set_angle(int degrees)` cuantiza a 1° ≈ 11 µs. El LEDC a 14 bits/50 Hz tiene una resolución de **1.22 µs (~0.1°)** que no se aprovecha. En movimientos lentos el *smoothstep* produce escalones de 1° al inicio y al final.
- El `(int)` en `from + (int)((to-from)*e)` trunca hacia cero, con un sesgo asimétrico según el sentido del movimiento.
- **No hay *trim* por servo.** Los MG90S varían ±5–10° en el centro, y el estriado del horn introduce hasta ~8°. Hoy la única forma de compensar es editar las poses.

**Solución propuesta:** trabajar en **microsegundos con `float`**, y una tabla de calibración por pata:

```c
typedef struct { gpio_num_t gpio; ledc_channel_t ch; int8_t dir;  // +1 / −1
                 float center_us; float us_per_deg; float min_deg, max_deg; } servo_cal_t;
```

Se guardaría en NVS y se ajustaría desde la consola serie (`trim fl +12`, `save`) sin recompilar.

### M3 🟠 Límites mecánicos y de pulso

- `SERVO_MIN_US 500` / `SERVO_MAX_US 2500`, mientras que el reporte técnico (Ec. 3) dice **500–2400 µs**: código y documento no coinciden.
- **Lie down** y **Dance** mandan `{180,180,0,0}`. En muchos MG90S, 500/2500 µs empuja contra el tope interno: zumbido, corriente de bloqueo (~0.7–1.2 A por servo) y calentamiento.
- La función de *clamp* existe solo en grados 0–180, sin límites por pata.

**Solución:** límites suaves por pata (p. ej. 10–170°), aplicados en el motor y no en cada animación.

### M4 🟠 Las marchas se mueven a tirones (paran en cero en cada segmento)

`anim_walk` encadena cuatro `ease_to` por ciclo; cada *smoothstep* termina con velocidad 0, así que la pata **se detiene 4 veces por ciclo**. Además mueve las dos delanteras juntas y luego las dos traseras (un *bound*), que con 1 GDL por pata balancea el cuerpo de adelante hacia atrás.

**Solución:** un **generador de patrones central (CPG)** sinusoidal para todas las marchas:

```
θ_i(t) = centro_i + A_i · sin(2π·f·t + φ_i)     con rampa de amplitud al entrar y salir
```

- **Trote diagonal** (FL+BR en fase, FR+BL desfasadas 180°): siempre hay dos apoyos en diagonal, así que el cuerpo es más estable.
- **Girar** = amplitud distinta a izquierda y derecha. **Reversa** = fase invertida.
- Velocidad y continuidad sin interrupciones: la derivada es continua en todo el ciclo.

### M5 🟡 Interpolación: *smoothstep* → *minimum‑jerk*

El reporte justifica *smoothstep* (3t²−2t³). Su aceleración en t=0 y t=1 **no es cero** (±6), así que hay un escalón de aceleración al arrancar y al frenar. El polinomio quíntico *minimum‑jerk* (`10t³ − 15t⁴ + 6t⁵`) tiene velocidad **y** aceleración nulas en los extremos, con un costo de cómputo despreciable. Es el estándar en robótica para trayectorias punto a punto.

### M6 🟡 "Good boy" sin interpolar

```c
set_bl(wag_angles[i]); set_br(180 - wag_angles[i]); delay_ms(wag_times[i]);
```

Son saltos de 30–40° de golpe. Se convierte en una oscilación sinusoidal amortiguada con el mismo CPG.

### M7 🟡 Poses "overshoot" que no lo son

- Sit down: `sit {..,110,110}` → `bounce {..,120,120}` → `settle {..,135,135}`. Es monótono, no hay rebote.
- Lie down: `overshoot {120,120,50,50}` → `settled {180,180,0,0}`. Igual.

Los comentarios de dirección también se contradicen: `servo.c` dice "lower = forward sweep" y `anim_stretch` dice "front legs reach forward (low angle = forward)", pero usa 160. Hace falta **documentar el marco de referencia** de cada pata (qué es + y qué es −) en un solo lugar.

### M8 🟡 Torque de retención y estado

- Todas las animaciones terminan con `pwm_off_all()`: el robot queda sin torque. Al sentarse o estirarse, el peso puede mover las patas y `cur` ya no refleja la posición real. La siguiente animación arranca desde una posición "creída", no la real.
- **Propuesta:** mantener el PWM activo mientras haya actividad y apagarlo (*detach*) tras N segundos de inactividad. El primer movimiento después del *detach* debe ser lento.
- `reset_to_neutral()` al inicio de **todas** las animaciones (aunque ya esté en neutral) añade ~650 ms de latencia percibida. El reporte describe una MEF, pero en el código no existe estado de pose. Con un estado real se puede pasar directo, por ejemplo de sentado a acostado.

### M9 🟡 Energía y ruido eléctrico

- Los 4 servos arrancan **en el mismo instante** en cada transición, lo que suma picos de corriente, hunde el riel de 5 V e introduce ruido en el micrófono. Un desfase de 10–20 ms entre patas reduce el pico sin notarse a la vista.
- Recomendación de hardware: un capacitor electrolítico de **470–1000 µF** en el riel de servos, cerca de los conectores.

---

## 2. Voz — "que escuche a la primera"

### V1 🔴 "Walk" no está configurado

`sdkconfig`, línea 642: `CONFIG_EN_SPEECH_COMMAND_ID4="KcM hmR"` ("come here"). El README y el reporte (Tabla VII) dicen `WeK`. En la práctica, **decir "walk" no hace nada, y decir "come here" hace caminar al robot.**

### V2 🟠 Dos palabras de activación cargadas

`CONFIG_SR_WN_WN9_JARVIS_TTS=y` **y** `CONFIG_SR_WN_WN9_HIJOLLY_TTS2=y`. Compilando el firmware actual se confirma que **ambos modelos se empaquetan** en `srmodels.bin` (`wn9_jarvis_tts` y `wn9_hijolly_tts2`). La AFE de esp‑sr 2.x admite `wakenet_model_name` y `wakenet_model_name_2`. Hay que dejar solo Jarvis, porque la segunda:
- añade falsas activaciones con "Hi Jolly",
- y consume flash y RAM.

### V3 🟠 Sin retroalimentación de "te estoy escuchando"

El XIAO no tiene bocina, así que el aviso de activación no suena (`bsp_audio_play` → `ESP_FAIL`). El usuario no sabe cuándo hablar, y esa es una causa común de "no me entendió a la primera". Propuesta:
- **LED de usuario del XIAO (GPIO21, activo en bajo):** encendido = escuchando, parpadeo = comando aceptado, apagado = esperando "Jarvis".
- **Micro‑gesto** opcional: un asentimiento de 6–8° y menos de 200 ms con las patas delanteras.

### V4 🟠 Comandos desfasados y sin interrupción

- `xQueueCreate(5, sizeof(int))` + `servo_Task` bloqueada durante animaciones de hasta ~15 s (Dance): todo lo que se reconozca en ese tiempo **se ejecuta después, en fila**.
- No hay comando **"stop"**.
- **Propuesta:** cola de 1 elemento con `xQueueOverwrite` (gana el último comando). El motor revisa una bandera de aborto en cada tick de 20 ms. "Stop" tiene prioridad e interrumpe en menos de 20 ms y vuelve a neutral suavemente.

### V5 🟠 Modelo MultiNet5 fonético → MultiNet7 con texto

- Hoy se usa `MULTINET5_SINGLE_RECOGNITION_QUANT8` con fonemas escritos a mano (`SgT DtN`).
- Con **MultiNet7 (`mn7_en`)** los comandos se escriben **en inglés normal** ("sit down") y el modelo es más preciso. El XIAO S3 Sense tiene 8 MB de PSRAM, suficiente.
- **Varias frases por acción** con `esp_mn_commands_add()` (sí existe en esp‑sr 2.x): `"sit"`, `"sit down"`, `"please sit"` → mismo ID. Es lo que más aumenta la tasa de acierto en la práctica.
- Los comandos se definen **en código** (`commands.c`), versionados y legibles, en lugar de en `sdkconfig`. En esp‑sr 2.4.0, el menú "Add English speech commands" de `menuconfig` solo existe para MN5 (`depends on SR_MN_EN_MULTINET5_...`), así que con MN7 es obligatorio hacerlo en código.
- Espacio: `mn7_en` ocupa 2.7 MB (frente a 2.1 MB de `mn5q8_en`). Junto con `wn9_jarvis` (289 KB) y `vadnet1_medium` (289 KB), cabe en la partición `model` de 5168 KB.

### V6 🟡 Ganancia, AGC y modo de la AFE

- El micrófono PDM del XIAO entrega un nivel bajo. `afe_config_t` permite `afe_linear_gain` (0.1–10) y `agc_init/agc_mode`. Hoy no se usan.
- `AFE_MODE_LOW_COST`: el núcleo 1 está prácticamente libre, así que se puede probar `AFE_MODE_HIGH_PERF`.
- `wakenet_mode`: probar el modo de detección más sensible y medir las falsas activaciones.
- `multinet->set_det_threshold()` permite ajustar el umbral, y se registra `prob` para calibrarlo con datos reales.

### V7 🟡 Escucha continua tras cada acción

Con `multinet->create(mn_name, 6000)`, la ventana de 6 s **ya expiró** cuando termina una animación larga, y hay que volver a decir "Jarvis". **Propuesta:** al terminar cada movimiento, `multinet->clean()` y se reabre una ventana de escucha de N segundos ("modo conversación"). El LED indica que sigue escuchando.

### V8 🟡 Auto‑ruido de servos

Los servos suenan mientras se mueven, y el micrófono está a centímetros. Durante el movimiento solo se aceptan **"stop"** (y comandos con probabilidad alta). El resto se descarta, no se encola.

### V9 🟢 Otros

- `feed_Task` ignora el `esp_err_t` de `esp_get_feed_data`: si falla la lectura I2S, se alimenta basura a la AFE.
- `CMD_*` en `main.c` son números mágicos desacoplados de la configuración. Se centralizan en un `enum` junto a la tabla de frases.

---

## 3. Configuración, compilación y repositorio

| # | Hallazgo | Acción |
|---|---|---|
| C1 🟠 | `sdkconfig.defaults.esp32s3` pide **16 MB de flash**, `WN9_HIESP` y MN5; `Kconfig.projbuild` tiene **Korvo‑1** como placa por defecto. Quien borre `sdkconfig` o use `set-target` obtiene un firmware que no arranca en el XIAO (8 MB). | Regenerar con `idf.py save-defconfig` desde la configuración XIAO y poner XIAO por defecto. |
| C2 🟡 | `component_compile_options(-w)` en `main` y `hardware_driver`. | Quitarlo de `main` y corregir las advertencias. |
| C3 🟢 | 33 cabeceras `me_*.h` (~3.5 MB de fuente) + `speech_commands_action.c` + dependencia `led_strip`: código del ejemplo de Espressif sin uso en el XIAO. El enlazador ya los descarta (el binario pesa 731 KB, 65 % libre), pero alargan la compilación y confunden. | Eliminar del repo. |
| C4 🟢 | Archivos residuales: `sdkconfig.old`, `idf_component.yml.bak`, `Kconfig.projbuild.new`. | Borrar y añadir un `.gitignore` (`build/`, `managed_components/`, `sdkconfig.old`). |
| C5 🟢 | `COMPILER_OPTIMIZATION_DEBUG` (‑Og). | `‑O2` (PERF) da más margen de CPU a la AFE. |
| C6 🟢 | Ruta `.../boards/esp32p4-function-ev-2mic/...` supera 260 caracteres en Windows: **el clon falla** si no se usa `git config core.longpaths true`. | Eliminar placas no usadas o documentarlo. |
| C7 🟢 | Sin CI. | GitHub Action con `espressif/esp-idf-ci-action@v1` (IDF 5.3.1) que compile cada PR. |

---

## 4. Documentación vs. código

| Tema | README / Reporte | Código |
|---|---|---|
| Comando Walk | `WeK` | `KcM hmR` (come here) |
| Rango de pulso | 500–2400 µs (Ec. 3) | 500–2500 µs |
| Núcleos | Audio en núcleo 0, movimiento en núcleo 1 | `detect` en 1; `feed` **y** `servo` en 0 |
| PWM "a 50 Hz exactos" | Actualización determinista | Pasos de 0–10 ms con jitter de tick |
| MEF de poses | "Evalúa la configuración actual" | Siempre `reset_to_neutral()` |
| Autonomía | 90 min (texto) / ≈45 min (Tabla XI) | — |
| Wake word | Solo "Jarvis" | Jarvis + Hi Jolly |

---

## 5. Movimientos nuevos propuestos (1 GDL por pata)

| Comando (inglés, MN7) | Acción | Técnica |
|---|---|---|
| `stop` / `freeze` | Aborta y vuelve a neutral | Bandera de aborto + rampa |
| `go back` / `walk back` | Caminar hacia atrás | CPG trote diagonal, fase invertida |
| `turn left` / `turn right` | Girar sobre su eje | CPG con amplitud diferencial izquierda/derecha |
| `hello` / `say hi` | Saluda con la pata delantera | Carga sobre 3 patas + oscilación de FL |
| `bow` | Reverencia de juego | Delanteras adelante, traseras atrás, mantener |
| `shake` | "Dame la pata" | Igual que hello, con un ritmo más lento |
| `wiggle` | Meneo de cuerpo | Pares izquierda/derecha en contrafase (alabeo) |
| `sleep` | Se acuesta y apaga PWM | Lie down + *detach* + LED apagado |

Las animaciones pasan a ser **datos** (tablas de *keyframes* `{pose, duración, easing}`) y no código repetido, así que añadir un movimiento es añadir una tabla.

---

## 6. Arquitectura propuesta para el PR

```
main/
  main.c            ← solo arranque
  voice.c/.h        ← AFE + WakeNet + MultiNet7, frases→ID, LED, escucha continua
  commands.c/.h     ← enum de comandos + tabla de frases (varias por comando)
  motion.c/.h       ← tarea 50 Hz (núcleo 1), vTaskDelayUntil, abort, keyframes, CPG
  servo_hal.c/.h    ← LEDC en µs, calibración por pata, límites, NVS
  animations.c      ← tablas de keyframes + parámetros de marcha
  console.c         ← (opcional) comandos serie: trim, test, play <anim>
```

**Plan de PR por etapas** (cada una compila y se prueba sola):
1. *Fix*: comando Walk, una sola wake word, `sdkconfig.defaults` del XIAO, limpieza y `.gitignore`.
2. Motor de movimiento 50 Hz + *minimum‑jerk* + µs/float + calibración + límites.
3. Voz robusta: MN7 + frases múltiples + LED + cola de 1 + stop + escucha continua + ganancia.
4. Marchas CPG (adelante, atrás, giros) y movimientos nuevos.
5. README/CI actualizados.

> **Nota sobre verificación:** el firmware actual (`742085a`) se compiló sin errores con ESP‑IDF 5.3.1 + esp‑sr 2.4.0 como línea base (app 0xB29A0 B, `srmodels.bin` 2.9 MB). Cada etapa del PR se compilará igual antes de subirla. La suavidad, el ajuste de ganancia y los umbrales de voz **requieren prueba física en el robot**; el código expondrá los parámetros (ganancia, umbral, trims) por consola para ajustarlos sin recompilar.
