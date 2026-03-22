# M5 Atom Art-Net Node Fixture Profile

This repository defines fixture profile data, validation assets, and firmware baselines for an M5 Atom Lite Art-Net to WS2812 node.

## Structure

- `profiles/` fixture profile JSON files (versioned)
- `docs/` channel maps, modes, and behavior notes
- `tests/frames/` DMX frame fixtures for repeatable visual tests
- `firmware/` firmware baselines and references

## Current Device Assumptions

- Transport: Art-Net over Wi-Fi
- Universe: 1 (single universe mode)
- Pixel protocol: WS2812/WS2812B
- Physical segments:
  - Button pixels: 25
  - Strip pixels: 720
  - Backlight pixels: 720

## Fixture Profile Workflow

1. Update profile JSON in `profiles/`
2. Update mapping notes in `docs/`
3. Add/update frame fixtures in `tests/frames/`
4. Run visual comparison against known scenes
5. Bump profile version when behavior changes

## Next Steps

- Define first production mode constraints (single-universe vs multi-universe)
- Add a profile validator script
- Add expected output captures per test frame
