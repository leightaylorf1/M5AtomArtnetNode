# Channel Map — Control-Channel Mode

Firmware: `M5AtomLite_LEDStrip_Fixture v1`

## Overview

This fixture uses a **10-channel control map** driven by Art-Net universe 1.  
Instead of per-pixel DMX mapping, a small block of channels defines colour, pattern,  
and global intensity. Both outputs render the same generated effect simultaneously.

## DMX Start Address

- Default: **channel 1** (1-based)
- Configurable: set `dmxStartAddress` in firmware (valid range 1–503)
- The 10-channel window must fit entirely within the 512-channel universe

## Channel Offset Table

| Offset | Channel (at default addr 1) | Name           | Range | Notes |
|--------|----------------------------|----------------|-------|-------|
| +0     | 1                          | Primary Red    | 0–255 | |
| +1     | 2                          | Primary Green  | 0–255 | |
| +2     | 3                          | Primary Blue   | 0–255 | |
| +3     | 4                          | Tertiary Red   | 0–255 | Accent for Gradient pattern |
| +4     | 5                          | Tertiary Green | 0–255 | |
| +5     | 6                          | Tertiary Blue  | 0–255 | |
| +6     | 7                          | Master Fader   | 0–255 | 0 = outputs off |
| +7     | 8                          | Pattern Select | 0–3   | See table below |
| +8     | 9                          | Speed          | 0–255 | 0 = slowest (~250 ms/tick), 255 = fastest (~1 ms/tick) |
| +9     | 10                         | Intensity      | 0–255 | Combined with Master: output = colour × master/255 × intensity/255 |

## Pattern Reference

| ID | Name     | Description |
|----|----------|-------------|
| 0  | Solid    | Fill with primary colour |
| 1  | Pulse    | Sinusoidal brightness oscillation on primary colour |
| 2  | Chase    | Single lit pixel travelling across the strip |
| 3  | Gradient | Linear blend from primary to tertiary across each output |

## Outputs

| Segment    | GPIO | Cable         | Pixels | Buffer start |
|------------|------|---------------|--------|---------------|
| Button     | 27   | Internal      | 25     | 0             |
| Output One | 26   | White Grove   | 720    | 25            |
| Output Two | 32   | Yellow Grove  | 720    | 745           |

- **Button** is reserved for device state feedback (not DMX-controlled).
- **Output One** and **Output Two** always render the same pattern simultaneously.

## Fail-Dark Behaviour

If the incoming Art-Net frame is shorter than the required start-address window,  
or if the window extends beyond channel 512, `master` is set to 0 and both  
outputs go dark until a valid frame arrives.

## Colour Order Detection

Hold the M5 Atom button during boot → **GRB** wiring  
Release (default) → **RGB** wiring
