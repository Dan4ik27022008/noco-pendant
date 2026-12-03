# Crab preview

Renders every CrabFace animation to a PNG contact sheet on your PC, so you can
tweak looks without flashing the pendant. Needs `g++` and Python with Pillow.

```
cd tools/crab-preview
./build.sh
python3 render.py sheet.png
```

`./sim <stateIndex> <seconds> [tilt]` prints raw frames as JSON (50 ms steps).
Colours are approximate: real LEDs are brighter and dithered.
