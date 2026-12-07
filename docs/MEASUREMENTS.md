# Ghost Sentinel Lite — Measurements and Test Records

*Türkçe: [OLCUMLER.md](OLCUMLER.md)*

Hardware: NUCLEO-L476RG (STM32L476RG, MSI 4 MHz, Range 2) · Sound module (electret + LM393, AO/DO) ·
2× Waveshare SX1262 868M LoRa HAT (Ebyte E22-900T22S) · FreeRTOS (CMSIS-RTOS2) · Measurement: multimeter on JP6 (IDD)

---

## 1. Power and current measurements (MCU at 3.3 V, LoRa HAT at 5 V; measured at JP6)

> Power is computed from the measured current and the supply voltage: **P = V × I** (MCU and sound module at 3.3 V, LoRa HAT at 5 V).

| Mode | Current (measured) | Power (P = V·I) | Note |
|---|---|---|---|
| Sleep mode (CPU halted, clocks running) | ~800 µA | ~2.6 mW | |
| **Stop 2, bare-metal** (EXTI wake-up) | **1–2 µA** | **~3–7 µW** | Matches the theoretical value in the report |
| FreeRTOS, tickless **off** | ~1 mA | ~3.3 mW | Woken by SysTick every 1 ms |
| FreeRTOS, debugger connected | ~70 µA | ~0.23 mW | Debug unit stays powered in Stop |
| **FreeRTOS + tickless idle (LPTIM1)** | **20–30 µA** | **~66–99 µW** | ~40× improvement. Gap to bare-metal is an open issue (see §8) |
| MCU awake (4 MHz) | **1.2 mA** | **~4.0 mW** | Within the expected range (§1.1) |
| Sound module (with LEDs) | **3 mA** | **~9.9 mW** | at 3.3 V; within the expected range (§1.1) |
| LoRa HAT (WOR / Mode 0 / sleep) | **0.5 / 16 mA / 2–3 µA** | **2.5 / 80 mW / ~10–15 µW** | at 5 V; within the expected ranges (§1.1) |
| Tickless + IWDG enabled, sleeping | **2–30 µA** | **~7–99 µW** | Same range as without IWDG (§7) |
| MCU running continuously (task stuck, IWDG test) | **~1 mA** | ~3.3 mW | |
| On-board status LED LD2 | **~2.5 mA** | ~8.3 mW | ~100× the sleep current (§7) |
| MCU running + LD2 on | **~3.5 mA** | ~11.6 mW | |
| Main power ON, LD2 disabled, MCU sleeping | **µA level** | **µW level** | LD2 cost removed (`STATUS_LED_ENABLE 0`) |

![STM32L476 current by operating mode, log scale](img/fig1_current_by_mode.png)

*Measured at JP6. The log scale spans Stop 2 (~1.5 µA) to active (1.2 mA); tickless idle cuts the RTOS idle current ~40×.*

### 1.1 Expected values (datasheet + estimates, not measured)

This table is a reference based on datasheets and estimates; the measured values in §1 fall within these ranges. Values assume 3.3 V (sound module) and 5 V (HAT) supply.

| Component / mode | Expected | Basis |
|---|---|---|
| MCU core, Run, 4 MHz, Range 2 | ~0.4–0.5 mA | STM32L476 datasheet (~100 µA/MHz) |
| MCU, actual awake state on this board | ~1–1.5 mA | ~0.8 mA was already measured in Sleep (peripheral clocks on); Run should be above that |
| MCU during sound capture (ADC + DMA + TIM6) | ~1.5–2 mA for 128 ms | Run + ADC current |
| Sound module: LM393 | ~0.4 mA (max 1 mA) | LM393 datasheet |
| Sound module: electret microphone bias | ~0.2–0.5 mA | typical ~10 kΩ bias resistor |
| Sound module: power LED (red) | ~1–2 mA | assumes 3.3 V and ~1 kΩ series resistor |
| Sound module: pot (VR1) divider | ~0.1–0.3 mA | assumes a ~10 kΩ pot |
| **Sound module total (idle)** | **~2–4 mA** | sum of the above; +1–2 mA when the DO LED is on |
| E22-900T22S, Mode 0 continuous receive | ~15–17 mA | Ebyte user manual |
| E22-900T22S, transmit (22 dBm) | ~110–150 mA peak | Ebyte user manual (the node does not transmit) |
| E22-900T22S, deep sleep (Mode 3) | ~2–3 µA | Ebyte user manual |
| E22-900T22S, WOR receiver, 2000 ms period | ~0.1–0.5 mA average | estimate: a short listen window every period; not given in the datasheet |
| Waveshare HAT board overhead (LED, regulator) | +1–5 mA | estimate; the HAT may measure higher than the bare module |

**System budget (idle, sentinel mode), with measured values:**

| Item | Average current |
|---|---|
| MCU (tickless, measured) | 0.02–0.03 mA |
| Sound module (with LEDs, measured) | 3 mA |
| LoRa HAT, WOR (measured) | 0.5 mA |
| **Total** | **~3.5 mA** |

![Idle system current budget](img/fig2_power_budget.png)

**Takeaway:** the MCU side is down to µA, but the off-the-shelf modules keep the system at mA level; together the modules draw ~140× more than the MCU. A 2000 mAh battery would last years with the MCU alone, but only about 24 days with the modules. Next improvements:
- Remove the power LED on the sound module (~1–2 mA saved)
- Replace the LM393 with a nanoamp comparator or a wake-on-sound microphone
- Power a bare E22 module directly instead of the Waveshare HAT, and lengthen the WOR period (latency ↔ current trade-off)
- Cut the modules' supply with a switch controlled by the MCU

## 2. Duty cycle — from the logs

| Condition | Wall time | Awake time | Duty cycle |
|---|---|---|---|
| Bare-metal + LPTIM heartbeat (Step 4) | 110 s | 3.7 s | 3.4 % (3.5 s of it is the main-power window) |
| Tickless, no events | 120 s | 0.325 s | **0.27 %** |
| Tickless + 25 sound events (sound analysis on) | 1040 s | 7.8 s | 0.75 % |

## 3. Tickless idle verification

Sample log (Step 5b): `[120007 ms] HEARTBEAT ... awake=325 ms | stop2=19 (timer=17 event=2) sleep=119725 ms`
→ 119.7 s of 120 s spent in Stop 2; FreeRTOS time is kept without drift by LPTIM (timestamps advance in regular 10 s steps).

## 4. LoRa tests

| Test | Result |
|---|---|
| USB-TO-LoRa-HF (DTU) ↔ SX1262 HAT (E22), HAT air rate 0.3k/1.2k/2.4k/4.8k/9.6k/19.2k/38.4k/62.5k | **No communication at any rate** (either direction): same chip, different vendor firmware |
| HAT ↔ HAT, Mode 0 | ✅ Communication works |
| HAT (WOR transmitter, REG3=0x0B) → HAT (WOR receiver, REG3=0x03), WOR period 2000 ms | ✅ Message arrives with **1–2 s** latency. REG3 bit 3: 1 = transmitter, 0 = receiver (Ebyte documentation is correct) |
| HAT → Nucleo LPUART1, wake-up from Stop 2 | ✅ (after the fixes below) |

### Problems found and fixed
1. The RX/TX labels on the HAT's Pi header are written **from the Raspberry Pi's point of view** (HAT "RX" = module output).
2. With **PCLK1** as the LPUART1 clock source, the clock stops in Stop 2 and no byte can be received → **LSE** selected.
3. Wake-up on **start bit** instead of RXNE + **WUF interrupt** enabled (the method recommended by ST).
4. `USART_ISR_BUSY` check added so the MCU does not enter Stop 2 while a byte is being received.
5. LSE (32.768 kHz) at 9600 baud gives ~3.4 clock pulses per bit → noise/framing errors; the line buffer must not be reset in the error callback. Node HAT ↔ MCU UART lowered to **4800 baud** (REG0 = `0x42`, ~6.8 pulses per bit).
6. CubeMX generated an invalid PLLSAI1 setting for the ADC clock → `Error_Handler`; ADC clock moved to SYSCLK.
7. **Bytes lost in the middle of a message** (`uya`, `uan`, `ua` instead of `uyan`): the MCU re-entered Stop 2 after every byte (~14 wake-ups per message). Diagnostic test: with Stop 2 temporarily disabled (`tl_stop_lock = 1`) there were no errors at all → the cause was the Stop 2 transitions, not the UART clock.
8. Fix: **receive window**. `HAL_UARTEx_WakeupCallback` (start-bit wake-up) and every received byte set `tl_hold_until = now + 200 ms`; during this window the tickless idle hook uses plain WFI (Sleep) instead of Stop 2. Command matching uses `strstr`.
9. Diagnostic counters (`dbg busy / hold / lock`) show why Stop 2 was skipped. They caught a forgotten test line (`lock` was incrementing every ms).

### 4.1 Reliability (HAT → Nucleo, WOR)

| Configuration | Result | `err` | Stop 2 wake-ups / message |
|---|---|---|---|
| LPUART1 on LSE, 9600 baud | Most messages corrupted | 88 / 172 bytes | – |
| LSE, 4800 baud | 7–8 / 10 woke the node, characters lost mid-message | ~5 / 73 bytes | ~14 |
| LSE, 4800 baud + 200 ms receive window | **10 commands (3× `uyan`, 7× `wake`) received intact, all switched on main power** | **0 / 88 bytes** | **2** |

- Byte check: 10 × 6 bytes (`command\r\n`) + 28-byte foreign packet = 88 = `lora_bytes` → every received message was complete.
- Idle awake ratio ≈ 0.4 % (~35 ms awake between two heartbeats); the window costs ~0.6 s of light sleep (Sleep mode) per message.
- Log (150 s): `lora=11 | awake=5245 ms | stop2=47 (timer=25 event=22) sleep=144857 ms | lora_bytes=88 err=0 | dbg busy=315 hold=7093 lock=0`
- Note: the total number of commands sent in this run was not recorded separately; what was measured is that **received messages were lossless at the UART level**. Over-the-air (WOR) loss rate needs a separate test.

![LoRa link reliability across the three configurations](img/fig4_lora_reliability.png)

*Lowering the UART to 4800 baud and adding the 200 ms receive window took the byte error rate from 51 % to 0 %.*

### 4.2 Security observation
A packet from another device on the same channel was received: `{"target":"grp_1","poll":1}` (before the receive window it arrived corrupted as `{"targe":"gp_1","poll":}`). The firmware rejected the unknown command, but anyone sending `uyan` on the same channel could wake the sentinel → roadmap: NETID/address, E22 encryption key (REG 07–08), authenticated commands (sequence number + checksum).

## 5. Sound classification

Sampling: TIM6 → ADC1 (PA0) → DMA, 8 kHz, 1024 samples (128 ms). Features:
- **crest (peak/mean)**: max/mean of the energy in 16 × 8 ms blocks (shape in time)
- **hf %**: share of energy ≥ 1 kHz in a Goertzel sweep of 100–3000 Hz (100 Hz steps)
- Analysis time: **~1.43 M cycles = 358 ms @ 4 MHz, `-O0`** (`-O2` to be measured)

### Decision tree (final version)
```
crest ≥ 2.7 ?  → YES: hf ≥ 50 % ? → CLAP (power ON) / otherwise KNOCK (false alarm)
               → NO:  crest ≤ 2.5 AND hf ≥ 50 % ? → MOTOR (power ON) / otherwise OTHER (false alarm)
```
(The test set was recorded with the 3.5 / 2.0-without-hf thresholds; the 2.7 correction was proposed afterwards.)

### 5.1 Raw data — training set

| # | Sound | rms (mV) | peak-to-peak (mV) | crest | f_dom (Hz) | hf % |
|---|---|---|---|---|---|---|
| a1 | Clap | 2 | 61 | 5.4 | – | – |
| a2 | Clap | 7 | 77 | 6.9 | – | – |
| a3 | Clap | 3 | 37 | 2.9 | – | – |
| a4 | Clap | 15 | 227 | 6.8 | – | – |
| a5 | Clap | 7 | 83 | 4.2 | – | – |
| a6 | Clap | 15 | 137 | 3.6 | – | – |
| a7 | Clap | 5 | 60 | 4.0 | 1700 | 91 |
| a8 | Clap | 25 | 255 | 4.9 | 1900 | 91 |
| a9 | Clap | 6 | 68 | 4.1 | 1900 | 83 |
| a10 | Clap | 6 | 58 | 3.6 | 500 | 64 |
| a11 | Clap | 29 | 289 | 5.5 | 1400 | 80 |
| a12 | Clap | 5 | 48 | 3.6 | 2000 | 78 |
| a13 | Clap | 24 | 220 | 4.2 | 1800 | 87 |
| v1 | Knock | 4 | 53 | 7.3 | – | – |
| v2 | Knock | 6 | 98 | 8.3 | – | – |
| v3 | Knock | 3 | 29 | 4.7 | – | – |
| v4 | Knock | 9 | 132 | 9.5 | 100 | 10 |
| v5 | Knock | 10 | 125 | 6.5 | 400 | 22 |
| v6 | Knock | 6 | 76 | 7.6 | 100 | 6 |
| v7 | Knock | 10 | 96 | 6.6 | 100 | 16 |
| v8 | Knock | 13 | 138 | 6.1 | 100 | 9 |
| k1 | Speech | 2 | 21 | 2.3 | – | – |
| k2 | Speech | 68 | 404 | 1.7 | 600 | 6 |
| k3 | Speech | 17 | 130 | 2.3 | 300 | 2 |
| k4 | Speech | 36 | 265 | 2.4 | 1000 | 46 |
| k5 | Speech | 34 | 222 | 2.8 | 600 | 1 |
| m1 | Motor | 3 | 46 | 2.3 | 600 | 58 |
| m2 | Motor | 17 | 111 | 1.4 | 1500 | 94 |
| m3 | Motor | 20 | 137 | 1.5 | 1500 | 96 |
| m4 | Motor | 18 | 103 | 1.3 | 2000 | 98 |
| m5 | Motor | 16 | 99 | 1.4 | 1900 | 90 |
| m6 | Motor | 17 | 116 | 1.5 | 1200 | 88 |

Note: normal speech from a distance did not cross the DO threshold → the board never woke up (hardware pre-filter).

### 5.2 Raw data — test set (after the rule update)
Labels were inferred from the recording order (clap → knock → speech → motor); to be verified.

| # | Sound | rms | peak-to-peak | crest | f_dom | hf % | Decision | Power decision |
|---|---|---|---|---|---|---|---|---|
| 2 | Clap | 7 | 84 | 5.0 | 1200 | 81 | CLAP | ✅ |
| 3 | Clap | 9 | 117 | 4.4 | 1300 | 74 | CLAP | ✅ |
| 4 | Clap | 5 | 53 | 3.0 | 1200 | 77 | OTHER | ❌ missed |
| 5 | Clap | 20 | 224 | 4.9 | 1500 | 78 | CLAP | ✅ |
| 6 | Knock | 15 | 262 | 8.1 | 100 | 12 | KNOCK | ✅ |
| 7 | Knock | 4 | 36 | 4.9 | 100 | 26 | KNOCK | ✅ |
| 8 | Knock | 6 | 54 | 2.4 | 100 | 37 | OTHER | ✅ (power stayed off) |
| 9 | Speech | 25 | 194 | 2.1 | 300 | 28 | OTHER | ✅ |
| 10 | Speech | 3 | 45 | 1.9 | 2400 | 66 | MOTOR | ❌ false alarm |
| 11 | Speech | 21 | 167 | 1.8 | 600 | 5 | OTHER | ✅ |
| 12 | Speech | 19 | 152 | 2.0 | 600 | 32 | OTHER | ✅ |
| 13 | Motor | 8 | 53 | 1.5 | 1500 | 94 | MOTOR | ✅ |
| 14 | Motor | 27 | 198 | 1.2 | 2300 | 98 | MOTOR | ✅ |
| 15 | Motor | 13 | 87 | 1.4 | 1600 | 96 | MOTOR | ✅ |
| 16 | Motor | 15 | 98 | 1.7 | 1900 | 97 | MOTOR | ✅ |

### 5.3 Confusion matrices

**Training (initial rule, n=15, last full session):** 14/15 = 93 % (single error: speech → MOTOR)
**Training (updated rule, all samples with hf data):** 22/22 — optimistic, since the rule was tuned on the same data (overfitting)

**Test (updated rule, new data, n=15):**

| Actual ↓ / Decision → | CLAP | KNOCK | MOTOR | OTHER |
|---|---|---|---|---|
| Clap (4) | 3 | 0 | 0 | 1 |
| Knock (3) | 0 | 2 | 0 | 1 |
| Speech (4) | 0 | 0 | 1 | 3 |
| Motor (4) | 0 | 0 | 4 | 0 |

- 4-class accuracy: **12/15 = 80 %**
- Main-power decision accuracy: **13/15 = 87 %** (1 miss, 1 false alarm)
- Error analysis: (a) clap #4 — late wake-up, the peak was missed (crest 3.0); (b) speech #10 — very weak signal (rms 3 mV), spectrum dominated by noise.
- Proposed fix: impulse threshold 3.5 → 2.7 (to be validated with a new test set).

![Sound classification confusion matrix, test set](img/fig3_sound_confusion.png)

## 6. Main power control (wake → hold → feedback)

The first version switched main power on for a fixed 3 s (`osDelay(3000)`). Now a wake event turns main power **on and keeps it on** until a feedback event arrives. All transitions go through one function, `main_power_set(on, reason)`, which also logs the reason.

| Event | Action |
|---|---|
| Sound: `CLAP` / `MOTOR` | ON |
| LoRa `wake` / `uyan` | ON |
| LoRa `sleep` / `uyu` | OFF (remote feedback) |
| Button B1 | toggle (local feedback) |
| Heartbeat finds power ON for ≥ 10 min | OFF (safety timeout) |

### 6.1 Tests

| Test | Result |
|---|---|
| LoRa `uyan` → power ON, LED stays on | ✅ |
| LoRa `uyu` → power OFF, log shows on-time | ✅ |
| Clap turns power ON, button turns it OFF | ✅ |
| Second `uyan` while ON → `main power already ON` | ✅ |
| MCU keeps sleeping in Stop 2 while power is ON (`stop2` / `sleep` keep increasing) | ✅ |
| Safety timeout (10 min; test with a shortened value) | implemented, test pending |

### 6.2 Bug found in code review
The safety-timeout check was first placed **after** `break;` inside `case EVT_HEARTBEAT:`, so it could never run (dead code). The compiler gave no warning and normal tests passed, because they were shorter than 10 min. Moving the check above the `printf`/`break` fixed it. Lesson: a safety feature is only trusted after a test that actually triggers it.

## 7. Reliability: config, error handling, IWDG

Changes made after an external code review:

| Review point | Change |
|---|---|
| Hard-coded values | `Core/Inc/ghost_config.h` holds all timings, thresholds, LoRa commands and tickless constants. Pins stay as `.ioc` labels (`main.h`). A duplicate LPTIM definition in `tickless_lptim.c` was removed. |
| HAL return values ignored | Application HAL calls are checked. Recoverable errors are counted (`err uart_rearm / rx_recover / evt_drop / snd`) and printed in every heartbeat. `printf` uses a 10 ms timeout instead of `HAL_MAX_DELAY`. `Error_Handler` now switches main power off and resets the MCU instead of looping forever. The boot code checks ADC calibration and that the LPUART baud matches `LORA_UART_BAUD`. |
| No watchdog | IWDG: LSI 32 kHz, prescaler 256, reload 3124 → ~25 s. Fed from the application task on every 10 s heartbeat, frozen while the debugger halts the core. Reset cause printed at boot. |
| SPI / DIO1 / BUSY | Not applicable: the SX1262 is inside the E22 module (own MCU), the STM32 uses UART only. |

### 7.1 Fault-injection tests

| Test | Injected fault | Result |
|---|---|---|
| LoRa RX self-heal | `HAL_UART_AbortReceive_IT` from the button handler | Next heartbeat (≤ 10 s) printed `LoRa RX was stopped -> re-armed`, `rx_recover=1`; the next `uyan` switched main power on ✅ |
| Task hang | `while (1)` inside the application task | No heartbeat → IWDG reset after ~25 s; boot printed `Reset cause: IWDG (watchdog)`; system restarted with main power OFF ✅ |
| Watchdog vs. sleep | Normal operation, 90 s with Stop 2 | No spurious IWDG reset: feeding every 10 s is enough ✅ |

### 7.2 Status LED finding
LD2 mirrored the main power state from PA5 and drew **~2.5 mA**, about 100× the sleep current, so with main power on the sentinel was no longer a µA device. It is now a compile-time option (`STATUS_LED_ENABLE`, default 0). With LD2 disabled and main power on, the MCU current is back at µA level.

## 8. Open issues
- Safety timeout test with a shortened `POWER_MAX_MS`.
- Tickless current is 20–30 µA while bare-metal Stop 2 is 1–2 µA: Test A (Step 4 bare-metal + LPTIM measurement) and Test C (heartbeat off) to be done.
- `-O0` → `-O2` analysis time comparison.
- Real load with MOSFET/relay; load-side current.
- LoRa HAT current (Mode 0 / WOR periods / sleep) and a WOR period ↔ latency ↔ current table.
- Over-the-air LoRa loss rate (sent / received, counted test) and LoRa security (encryption key).
