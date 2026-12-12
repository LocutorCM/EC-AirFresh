# EC AIR EXCITER — EC AUDIO

Harmonic air and clarity processor for macOS, built with JUCE 8.0.8.

## Controls
- **MID AIR** — adjustable upper-mid harmonic excitation (0–12 dB internal range; displayed as 0–100%).
- **HIGH AIR** — adjustable high-frequency harmonic excitation (0–12 dB internal range; displayed as 0–100%).
- **MIX** — dry/wet blend (0–100%).
- **OUTPUT** — output trim (-12 to +12 dB; displayed as 0–100%).
- **POWER** — enables or disables processing.
- **BYPASS** — independent host-automatable bypass.
- **PRESET** — Warm & Airy, Bright Vocal, Open Master, Silky Top and Airy Acoustic.

## Formats and compatibility
- Audio Unit (AU), VST3 and Standalone.
- macOS 12 Monterey or later.
- Universal architecture (Intel x86_64 and Apple Silicon arm64).

## Build
GitHub Actions builds the AU, VST3 and Standalone targets. The workflow packages available formats in a ZIP artifact named `EC_AIR_macOS_12_Plus_Universal`.

## Installation
- AU: `~/Library/Audio/Plug-Ins/Components/`
- VST3: `~/Library/Audio/Plug-Ins/VST3/`

## Notes
The interface includes live input/output activity traces driven by the plugin's signal-level measurements. The current DSP path does not advertise oversampling; that feature should only be enabled after a dedicated oversampling implementation and validation.
