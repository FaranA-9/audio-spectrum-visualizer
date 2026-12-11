# Real-Time Audio Spectrum Visualizer

**EE211 — Linear Circuit Analysis | GIKI | Group 20 | December 2026**

A hardware music visualizer that separates an audio signal into three frequency bands using active analog filters, measures their amplitudes with an ESP32-S3, and renders audio-reactive patterns on a 64 × 32 HUB75 RGB LED matrix.

[Watch the demonstration (MP4)](media/demo.mp4) · [Read the final report](01_Documents/Project%20Report.pdf) · [View the poster](01_Documents/Poster.pdf)

## System architecture

![System architecture](03_MATLAB/Figures/system_architecture.png)

- Wired AUX input, AC coupling and buffered reference.
- LM324 active filter bank on a nominal 12 V supply with a buffered 6 V reference.
- Second-order Sallen–Key bass low-pass and treble high-pass filters; cascaded midrange band-pass filter.
- Attenuation and RC conditioning before ESP32-S3 ADC acquisition.
- DC-removed RMS amplitude estimation, baseline noise compensation and ten visualization modes.
- 64 × 32 HUB75 RGB matrix with logic-level translation using 74AHCT245N transceivers (as documented in the report).

## Experimental results

Half-power frequencies reported in the final project report:

| Channel | Measured | LTspice |
| --- | ---: | ---: |
| Bass (low-pass) | 306 Hz | 300.18 Hz |
| Midrange (band-pass) | 246–1785 Hz | 238.45–1649.91 Hz |
| Treble (high-pass) | 1605 Hz | 1614.77 Hz |

Reported differences between measurements and component-based analytical predictions range from 0.89% to 8.16%. The LTspice model is a simplified finite-gain amplifier model, not a full manufacturer model. Adjacent bands overlap; the system is a three-band visualizer, not a high-resolution FFT spectrum analyzer. Display-associated ADC interference and limited sampling bandwidth remain limitations.

![Filter magnitude response](03_MATLAB/Figures/filter_magnitude.png)

![ADC tone discrimination](03_MATLAB/Figures/adc_discrimination.png)

## Repository guide

| Directory | Contents |
| --- | --- |
| [`Project_Code_V7/`](Project_Code_V7/) | Final Arduino firmware |
| [`02_LTspice/`](02_LTspice/) | Seven circuit stages, schematics, netlists, local models and simulation screenshots |
| [`03_MATLAB/`](03_MATLAB/) | Analytical models, MATLAB scripts, Python solver, and exported figures/results |
| [`04_Experimental_Data/`](04_Experimental_Data/) | Measured component values, frequency sweeps, ADC tests and supporting CSV/XLSX data |
| [`01_Documents/`](01_Documents/) | Final report, poster, presentation and measurement workbook |
| [`media/`](media/) | Final demonstration video |

## Reproducing the project

### Circuit simulation

Open the numbered `.asc` schematics in LTspice. Keep the supplied `.asy` symbols and `LM324_LINEAR.lib` alongside the schematics and `.cir` netlists. Start with the reference and input stages before inspecting the individual filters and integrated filter bank. Generated simulator caches and raw waveform files are not included; rerun the simulations to regenerate them.

### Numerical analysis

The existing directory names are retained because the analysis scripts use relative paths. From the repository root, optionally regenerate the linear-model CSVs with Python 3 and NumPy:

```sh
python -m pip install -r requirements.txt
python 03_MATLAB/solve_linear_model.py
```

In MATLAB, run:

```matlab
run('03_MATLAB/run_analysis.m')
```

The scripts use the included experimental CSV files and write analysis results to `03_MATLAB/MATLAB_Output/`. Exported figures are included for browsing without MATLAB.

### Firmware

Open `Project_Code_V7/Project_Code_V7.ino` in Arduino IDE. Install ESP32 board support and the ESP32 HUB75 LED Matrix Panel DMA Display library. Select the matching ESP32-S3 board, verify pin mappings against the sketch and hardware, and upload. Serial telemetry uses 115200 baud. ADC inputs are GPIO 1, 2 and 4 for bass, midrange and treble respectively. Do not connect the nominal 12 V analog signals directly to the ESP32 ADC. Use the documented conditioning circuit and common ground.

## Project credit and reuse

Completed as a team project by EE211 Group 20 at Ghulam Ishaq Khan Institute of Engineering Sciences and Technology. See the final report for team attribution and references. No new open-source license is asserted; obtain the relevant contributors’ permission before redistributing or reusing materials. The submitted report and original experimental records are retained without substantive edits.
