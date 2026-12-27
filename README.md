# Spectrum Analyzer (频谱分析仪) — MSP430FR2355

![MCU](https://img.shields.io/badge/MCU-MSP430FR2355-blue?style=flat-square)
![Sampling](https://img.shields.io/badge/Sampling-20.48%20ksps%20%7C%202.048%20Msps%20ETS-red?style=flat-square)
![FFT](https://img.shields.io/badge/FFT-TI%20DSPLib%20Q15%20(2048--pt)-orange?style=flat-square)
![Display](https://img.shields.io/badge/Display-TJC%20800%C3%97480%20Capacitive-green?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-lightgrey?style=flat-square)

> **基于 MSP430FR2355 的双模式数字频谱分析仪**（电子设计竞赛培训任务 14，2026.07 独立完成）。双极性输入经 BNC 50 Ω 端接、AD823 电平抬升（+1.25 V 偏置，中点码 2048）送入片内 12 位 SAR ADC；TI DSPLib 定点 2048 点 FFT 后，通过陶晶驰 TJC8048X543 800×480 电容触摸屏实时显示频谱（mV / dBV 双单位切换）、峰值与 SFDR。
> **低速模式** 20.48 ksps × 2048 点（10 Hz–7 kHz，分辨率 10 Hz）；**高速模式** 用 Timer_B1 `OUTMOD_3` 产生 32 个相位、每相位 64 个脉冲的 64 kHz 触发序列，以 **64 ksps 实际采样率实现 2.048 Msps 等效交织采样**（1 kHz–100 kHz，分辨率 1 kHz）；针对异步时钟累积误差，改接 **外部 24.576 MHz 有源晶振**并采用 **等精度测频 + CCR0 小数累加 ±1 补偿**，使 70 kHz 输入下 SFDR 由约 **20 dB 提升至 68.9 dB**（要求 > 60 dB）。
>
> **A dual-mode digital spectrum analyzer on MSP430FR2355**: 12-bit SAR ADC + AD823 50 Ω/bias front-end, TI DSPLib Q15 2048-point FFT, TJC 800×480 touch display with mV/dBV switch, peak & SFDR readout. Beyond 20.48 ksps real-time sampling (10 Hz–7 kHz), it achieves **2.048 Msps equivalent-time interleaved sampling** from a 64 ksps ADC, with an external 24.576 MHz crystal and equal-precision frequency measurement + fractional CCR0 compensation lifting the 70 kHz SFDR from ~20 dB to **68.9 dB**.

## 📸 Live Demonstration

| Spectral Refresh — Sweeping Test Frequencies (2.048 Msps mode) | Hardware Prototype |
|---|---|
| ![Spectrum Demo](docs/images/demo-spectrum.gif) | ![Hardware](docs/images/hardware-setup.jpg) |
| TJC 800×480 screen (MODE = 2.048 Msps): multi-harmonic → single-tone spectrum while generator frequency is stepped | TJC capacitive touch screen + MSP430FR2355 LaunchPad + analog front-end (perfboard, face side) |

| Touch Screen — 2.048 Msps Single Tone | Spectrum @ 7 kHz, 10 mV Input | Spectrum @ 7 kHz, 1 V Input |
|---|---|---|
| ![Screen](docs/images/screen-spectrum.jpg) | ![10mV](docs/images/spectrum-7khz-10mv.png) | ![1V](docs/images/spectrum-7khz-1v.png) |

🎬 **Demo video & TJC HMI project (`Spectrum_Analyzer.HMI`)** are attached to **[Releases](https://github.com/cw-logic/spectrum-analyzer/releases)**.

## 📊 Task Requirements vs. Implementation

From the training task sheet (150-point rubric; summarized here — the internal task document itself is not redistributed):

| # | Requirement | Implementation / Result |
|---|---|---|
| 1 | 20.48 ksps, 2048 points; time-domain + linear/log spectrum on CCS Graph; **SFDR > 60 dB** | Low-speed mode: Timer_B1 `CCR0 = 1199` → 20.48 ksps; 2048-pt FFT; CCS Graph screenshots included (time-domain, 7 kHz @ 10 mV / 1 V); SFDR computed on-device (`FFT_Analyze`) |
| 2 | Use minimal TI **MSP-DSPLIB** `msp_fft_fixed_q15` | Calls ROM routine `MAP_msp_fft_fixed_q15` with 2048-pt twiddle table; minimal DSPLib sources bundled (`msp_fft_fixed_q15.c`, `msp_cmplx_fft_fixed_q15.c`) |
| 3 | FFT → capacitive screen amplitude spectrum, accuracy < 2%, clear units | TJC8048X543 800×480; **mV / dBV** toggle; measured amplitude error (10 Hz–7 kHz, 1 V in): mean **0.69%**, ≤1.51% up to 6.2 kHz, 2.08% @ 7 kHz / 2.39% @ 6.5 kHz (band edge) |
| 4 | Refresh rate > 2 Hz | ≥ 2 Hz |
| 5 | Bipolar input, 50 Ω impedance, 10 mV–1 V, 10 Hz–7 kHz, 10 Hz resolution | BNC + 50 Ω termination; AD823 non-inverting summing amp raises signal onto **+1.25 V** bias; Δf = 20.48 k / 2048 = **10 Hz** |
| 6 | `OUTMOD_3` 2048 pulses @ 64 kHz, duty 1/64, 3/64 … 63/64, 64 pulses each | TB1 `CCR0 = 383`, `CCR1 = 12p + 6` (p = 0…31) updated inside the ADC ISR every 64 samples |
| 7 | Restore interleaved data to normal waveform & show spectrum | In-place **matrix transpose** `buf2[32r + p] = buf1[64p + r]` → 2048-pt waveform @ 2.048 Msps → FFT |
| 8 | Async clock accumulation analysis & CCR0 ±1 correction | 32-bit extended capture timestamps (TB2 overflow compensated); fractional correction accumulated in Q24, applies `TB1CCR0 = 383 ± 1` |
| 9 | Auto-measure unknown source clock, 70 kHz / 1 Vpp **SFDR > 60 dB** | eCOMP1 converts input to LVTTL → TB2 capture; equal-precision gate 0.25 s; **SFDR 68.9 dB** (vs ~20 dB with internal FLL) |
| 10–12 | Demo video, summary report, on-time delivery | Video in Releases; 14-page design report in `docs/` |

### Measured Amplitude Accuracy (10 Hz–7 kHz, 1 V input — [`docs/measured-accuracy.xlsx`](docs/measured-accuracy.xlsx))

| Frequency | 10 Hz | 100 Hz | 1 kHz | 4 kHz | 6.2 kHz | 6.5 kHz | 7 kHz |
|---|---|---|---|---|---|---|---|
| Measured (V) | 1.00202 | 1.00026 | 0.99975 | 0.99026 | 0.98486 | 0.97607 | 0.97917 |
| Relative error | 0.20% | 0.03% | 0.03% | 0.97% | 1.51% | 2.39% | 2.08% |

<details>
<summary>Full 24-point measurement table</summary>

| Freq (Hz) | Measured (V) | Error (V) | Freq (Hz) | Measured (V) | Error (V) |
|---|---|---|---|---|---|
| 10 | 1.002019 | +0.002019 | 3000 | 0.996032 | −0.003968 |
| 50 | 1.000394 | +0.000394 | 3200 | 0.992633 | −0.007367 |
| 100 | 1.000257 | +0.000257 | 3500 | 0.993906 | −0.006094 |
| 200 | 1.000029 | +0.000029 | 4000 | 0.990256 | −0.009744 |
| 500 | 1.000059 | +0.000059 | 4200 | 0.990548 | −0.009452 |
| 1000 | 0.999746 | −0.000254 | 4500 | 0.992138 | −0.007862 |
| 1200 | 0.999495 | −0.000505 | 5000 | 0.990853 | −0.009147 |
| 1500 | 0.999027 | −0.000973 | 5200 | 0.985378 | −0.014622 |
| 2000 | 0.998653 | −0.001347 | 5500 | 0.986407 | −0.013593 |
| 2200 | 0.997035 | −0.002965 | 6000 | 0.988477 | −0.011523 |
| 2500 | 0.997556 | −0.002444 | 6200 | 0.984858 | −0.015142 |
| 3000 | 0.996032 | −0.003968 | 6500 | 0.976073 | −0.023927 |
| 4000 | 0.990256 | −0.009744 | 7000 | 0.979165 | −0.020835 |
</details>

> *The error grows toward 7 kHz because of the AD823/analog front-end band edge and the 20.48 ksps single-pole response — see report Fig. 6 circuit.*

## 🧠 System Architecture

![System Block](docs/images/fig_system-block.png)

| Module | Implementation |
|---|---|
| Input / bias | BNC with 50 Ω termination → **AD823** non-inverting summing amplifier adding **+1.25 V** (mid-scale 2048 of 2.5 V VREF); 1 V full-scale maps to 0.25–2.25 V with 0.25 V headroom each side |
| ADC | MSP430FR2355 on-chip **12-bit SAR ADC** (2.5 V internal reference), Timer_B1 hardware trigger |
| Timers | **TB1**: PWM (OUTMOD_3) triggers ADC — 20.48 ksps (low) or 64 ksps 32-phase ETS (high). **TB2**: continuous SMCLK capture timer for equal-precision frequency measurement |
| FFT | TI DSPLib Q15 fixed-point `MAP_msp_fft_fixed_q15`, 2048 points; real FFT folded to 1024 complex bins |
| Display / link | TJC8048X543_011C capacitive touch (800×480) over UCA0 **38400 8N1** UART; waveform pushed in bulk (`addt a.id/b.id,0,730`) |

### Front-End Simulation (`hardware/input-matching-bias-circuit.ms14`)

![Frontend](docs/images/fig_frontend-multisim.png)

![Schematic](docs/images/fig_schematic.png)

The circuit is designed in **NI Multisim** (`hardware/input-matching-bias-circuit.ms14`) — 50 Ω termination, R1 = 50 Ω input path, R3 = 1 kΩ / R2 = 50 Ω feedback network, +1.25 V bias divider (R6 = 10 kΩ / R7 = 10 kΩ), OPA1612 follower buffers (report Fig. 6/8). Hardware was hand-soldered on perforated board:

| Face (TJC + MCU) | Back (routing) |
|---|---|
| ![Face](docs/images/hardware-setup.jpg) | ![Back](docs/images/hardware-back.jpg) |

## 🔬 Technical Highlights

### 1. Low-Speed Mode — Coherent 20.48 ksps × 2048 Points
- `fs = 24.576 MHz / 1200 = 20.48 ksps` (`TB1CCR0 = 1199`, `TB1CCR1 = 199`), 2048 samples → **10 Hz bin resolution**.
- Every test frequency in 10 Hz–7 kHz is a multiple of 10 Hz, so **no window function is needed** — the sampled frame is always an integer number of cycles (report §2.3).

### 2. High-Speed Mode — 2.048 Msps Equivalent-Time Interleaved Sampling
- Real ADC rate stays 64 ksps (`TB1CCR0 = 383`); by stepping the trigger phase in 32 steps (duty cycle 1/64, 3/64 … 63/64, 64 pulses each) the effective sampling rate becomes **32 × 64 kSps = 2.048 Msps** (488 ns per equivalent sample), giving 1 kHz resolution over 1–100 kHz.
- Phase stepping is done **inside the ADC ISR**: `TB1CCR1 = 12 * (sample_index >> 6) + 6` — every 64 samples the next phase starts, 12 SMCLK ticks (=488 ns at 24.576 MHz) per phase step.
- Reordering is a **matrix transpose**: `s_sample_buf2[32*r + p] = s_sample_buf1[64*p + r]` (`[phase][cycle]` row-major → `[cycle][phase]` time-major).

![Interleaved Sampling](docs/images/fig_interleaved-sampling.png)

![Storage Matrix](docs/images/fig_interleave-matrix.png)

### 3. Defeating Asynchronous-Clock Phase Error (FLL → Crystal → Fractional CCR0)
- **Root cause**: the internal FLL-derived SMCLK (~24.576 MHz from 32.768 kHz XT1) has ~200 ppm offset **plus random jitter**; for a 100 kHz input the 32 phase blocks accumulate > 4 rad of phase error → the reconstructed waveform truncates every 32 points and the fundamental energy is modulated onto ±64 kHz mirror spurs (SFDR collapses to ~20 dB at 70 kHz). Static compensation cannot remove FLL random jitter.
- **Fix step 1**: clock both TB1 (ADC trigger) and TB2 (capture) from an **external 24.576 MHz active crystal** (±20 ppm, deterministic drift).
- **Fix step 2 — equal-precision frequency measurement + fractional CCR0**:
  - eCOMP1 converts the input signal into LVTTL; TB2 captures its rising edges (CCI1B) with a 32-bit extended timestamp (overflow-count extension with capture/overflow race compensation: `if (TBIFG && ccr < 0x8000) ovf++`).
  - 4-state capture FSM (`ST_IDLE → ST_RUNNING_BEGIN → ST_RUNNING → ST_CLOSING`) gates for **614,400 SMCLK ticks (0.25 s)** between two signal edges: `R_meas = (tM − t0) / M` = SMCLK ticks per input period.
  - Block period target: `k = lround(24576 / R_meas)` whole signal periods per 64-sample block (`64·CCR0·Tclk = k·R_meas·Tclk` ⇒ `CCR0 = k·R_meas/64`); fractional part `frac = k·R_meas/64 − 384` is accumulated in a Q24 accumulator and when it overflows/underflows **TB1CCR0 toggles between 383+1 / 383−1** (dithering ±1 SMCLK tick), keeping every 64-pulse block phase-locked to the input.
- **Result — spectrum comparison at 70 kHz input**:

| Internal FLL, no compensation (~20 dB) | External crystal, no compensation | External crystal + CCR0 compensation (**68.9 dB**) |
|---|---|---|
| ![FLL](docs/images/fig_spectrum-fll-uncomp.png) | ![Xtal](docs/images/fig_spectrum-xtal-uncomp.png) | ![Comp](docs/images/fig_spectrum-xtal-comp.png) |

*(Report Figs. 3–5; 68.9 dB exceeds the 60 dB spec.)*

### 4. FFT Scaling, DC Removal & SFDR Calculation
- **Q15 conversion**: `(ADCMEM0 − 2048) << 4` (12-bit signed → Q15), then a **second-stage exact DC removal** (`Accu_Remove_DC`: 32-bit sum, rounded mean, subtract — residual bias removal before FFT).
- `FFT_Analyze()` computes linear magnitude once, finds the fundamental (skip DC bin), finds the **largest spur outside a ±10-bin guard** around the fundamental, and reports `SFDR = 20·log10(fund / spur)` plus `peak = fund · VOLTAGE_SCALE_K · 1000` (mV).
- Display units: **mV** (`mag · 7.629395e-5`) or **dBV** (`20·log10(M / 16384)`), encoded to the TJC bar chart as 0–255 over −80…0 dBV (`dbv10_to_wave`).
- Verified on CCS Graph (2048-pt time-domain & spectrum):

| Time Domain (2048 pts) | Spectrum (2048-pt FFT) |
|---|---|
| ![Time](docs/images/fft-time-domain-2048.png) | ![FFT](docs/images/fft-spectrum-2048.png) |

### 5. HMI Protocol & Memory
- Screen → MCU bytes: `0xCF` low-speed mode, `0xFC` high-speed mode, `0xEE` stop, `0xCD` mV unit, `0xDC` dBV unit.
- MCU → screen: bulk waveform transfer `addt a.id,0,730` / `addt b.id,0,730` + 730 point bytes (0–255 scaled), followed by numeric fields `low.pk` / `low.sf` / `high.pk` / `high.sf` via `.val=` (TJC `0xFF 0xFF 0xFF` terminator); custom `Float_to_String()` avoids printf bloat.
- All large buffers (`s_sample_buf1/2`, `fft_mag_buf`, `mag_lin`) are placed in **FRAM** via `#pragma DATA_SECTION(..., "my_data")` in `lnk_msp430fr2355.cmd`, preserving the 4 KB SRAM.

## 📂 Repository Layout

```
spectrum-analyzer/
├── firmware/                        # TI CCS project for MSP430FR2355 (import-ready)
│   ├── main.c                       # Dual-mode control, ETS reorder, equal-precision FSM, FFT analyze, TJC driver
│   ├── adc.c / adc.h                # ADC12_B init, Timer_B1 trigger, eCOMP1, Timer_B2 capture (adc.c reconstructed — see note)
│   ├── basic_function.c / .h        # Clock switching (24.576 MHz XT1), delays, GPIO init
│   ├── screen_driver.c / .h         # UART 38400 8N1 + Float_to_String formatter
│   ├── lnk_msp430fr2355.cmd         # Linker script (my_data buffers in FRAM)
│   ├── DSPLib*.h, msp_*_q15.c       # Bundled TI MSP430 DSPLib headers & Q15 FFT library sources
│   ├── .project / .cproject / .ccsproject / .settings / targetConfigs   # CCS project metadata (same-MCU template)
├── hardware/
│   └── input-matching-bias-circuit.ms14   # Multisim design: 50 Ω termination + 1.25 V bias amplifier
└── docs/
    ├── design-report.pdf / .docx    # 14-page design report (theory, ETS, clock correction, circuits, results)
    ├── measured-accuracy.xlsx       # 24-point amplitude accuracy sweep (10 Hz–7 kHz, 1 V)
    └── images/                      # Report figures, CCS Graph screenshots, hardware photos, demo GIF
```

## ⚠️ Notes on Repository Completeness

The original archived project folder contained only the application sources — **`adc.c` and the CCS project metadata were missing**. To keep the repository buildable:
- `firmware/adc.c` (definitions of `ADC_Init`, `TimerB1_Init`, `eCOMP_Init`, `TimerB2_Init`, declared in `adc.h`) was **reconstructed** from the calling code in `main.c` and the author's same-MCU sibling template (`9.PeriodicSignalMeter/adc12.c`). Register settings follow the report (12-bit ADC, Timer_B1 `OUTMOD_3`, eCOMP1, TB2 capture CCI1B). **Verify the ADC input channel** (set to A2 / P1.2 in `ADC_Init`) and comparator pins (P2.5/P2.4) against your board before flashing.
- CCS metadata (`.project/.cproject/.ccsproject`, `.settings`, `targetConfigs`) is reused from the author's same-device MSP430FR2355 project and renamed; open `firmware/` directly in Code Composer Studio.

## 🛠️ Building & Flashing (TI Code Composer Studio)

1. Import `firmware/` as a CCS project (device MSP430FR2355; project files included), build with the TI MSP430 compiler.
2. Hardware: MSP430FR2355 LaunchPad + external **24.576 MHz active crystal** on XT1 (P2.6/P2.7); analog front-end (BNC 50 Ω + AD823 bias circuit, see Multisim file); TJC HMI on UCA0 (P1.6/P1.7, 38400 8N1); eCOMP1 inputs P2.4/P2.5.
3. Flash via XDS110. On the TJC screen, press start for low-speed (20.48 ksps) or high-speed (2.048 Msps ETS) mode. In high-speed mode the firmware first runs a 0.25 s equal-precision frequency measurement (needs a valid input signal) before starting interleaved sampling.
4. TJC UI project: `Spectrum_Analyzer.HMI` is in Releases (open with TJC USART HMI software).

## 📚 Documentation Included

- **Design Report (14 pages, Chinese)** — FFT & DSPLib Q15 theory, interleaved sampling, clock-drift derivation and correction scheme, front-end impedance/bias design, system block diagram & schematic, hardware photos, and a full failure-analysis summary (including the phase-truncation every-32-points debugging story).
- **Measured Accuracy Workbook** — 24-point amplitude accuracy sweep.

## 👤 Contributions & Credits

- **Caiwei Zhao (赵才威)** — Independent design and implementation (sole author, 2026.07): analog front-end (50 Ω matching + AD823 bias circuit, Multisim design and soldering), MSP430 firmware in C (dual-mode ADC/Timer_B1 control, 2.048 Msps ETS interleaving & transpose, equal-precision frequency measurement with TB2 capture, fractional CCR0 compensation, DSPLib Q15 FFT & SFDR calculation, TJC HMI protocol), hardware bring-up and measurement, design report and demo video.

## 📄 License & Third-Party Notices

- Original firmware, Multisim design, documentation and figures are released under the **MIT License** (see [`LICENSE`](LICENSE)).
- TI MSP430FR2355, Code Composer Studio and MSP430 **DSPLib** (`DSPLib*.h`, `msp_*_q15.c`) are © Texas Instruments Incorporated and retain their original license headers.
- TJC HMI project file (`Spectrum_Analyzer.HMI`) is distributed via GitHub Releases for use with TJC USART HMI software.
