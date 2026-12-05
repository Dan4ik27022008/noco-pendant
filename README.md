# Noco pendant fluid simulation

A multi face pendant for Waveshare RP2350-Matrix module

Faces included:

- Fluid simulation + standby fluid creature
  Fluid simulation uses port of the Matthias Müller's JS fluid simulation code,
  see https://matthias-research.github.io/pages/tenMinutePhysics/index.html

  The standby fluid creature is my completelly original addon.
- Conway's Game of Life
- 6x4 pixel pet cat
- Minecraft stills
- Flappy Bird like game (you flap the pendant to raise)
- Classic Snake game (tilt to control)
- Heart polygon collision physics sim
- Hourglass: sand trickles through the neck along gravity; flip it to run it
  back (the sand changes colour on every flip)
- Lava lamp: metaball wax rising and sinking along gravity; shaking breaks
  the blobs up
- Fortune ball: shake it and let it settle for a yes / no / try-again sign
- Dice D6 and coin toss: shake, then lay the pendant down to see the result
- Mood ring: colour follows the RP2350's internal temperature sensor
  (shake it to show the temperature in degrees)
- Fireplace (tilt blows the flames), northern lights, kaleidoscope
- Aquarium, slowly rotating yin-yang, skull
- Winter: snowfall that piles up (shake it like a snow globe), Christmas
  tree, snowman / snowflake / gift, New Year fireworks

Faces with a picture turn it upright by themselves, whichever way the
pendant hangs. Each face's settings (colours, speeds) are at the top of its
`.cpp` file; the list of faces and their order is `kFaceFactories` in
`main.cpp`.

# Checkout and build

```
git clone https://github.com/poconoco/water-matrix.git ~/water-matrix
cd ~/water-matrix
git submodule update --init --recursive
mkdir build
cd build
cmake ..
make -j12
```

# Reboot RP2350 into boot mode

Either by resetting with boot button pressed, or by attaching to a USB and running a command assuming board usb serial got mapped to `/dev/ttyACM0`:

```
stty -F /dev/ttyACM0 1200
```

# Flash the new firmware

Assuming Pi Pico was mounted automatically at `/media/$USER/RP2350/`:

```
cd ~/water-matrix/build
cp main.uf2 /media/$USER/RP2350/
```

Or just drag and drop using your file manager

# Quick rebuild + reflash

When you applied any changes to the source, you can use a one-line command to rebuild and flash it, should be run from the `~/water-matrix/build` workdir:

```
make -j12 && stty -F /dev/ttyACM0 1200 && sleep 5 && cp main.uf2 /media/$USER/RP2350/
```

# Power saving

The firmware is tuned to stretch the small battery:

- Runs at 96 MHz / 1.00 V instead of the SDK's 150 MHz / 1.10 V (see
  `PENDANT_SYS_CLK_HZ` in `CMakeLists.txt` and `kCoreVoltage` in `main.cpp`).
- The main loop is paced at 400 frames/s and sleeps between frames; the LED
  matrix is fed by DMA instead of the CPU waiting on it.
- The gyroscope is only powered while a face that uses it (crab, flappy) is
  on screen.
- In sleep (face down, or the auto power-off timer) the chip goes fully
  dormant and is woken by the IMU's wake-on-motion interrupt, then checks for
  the shake gesture. Set `kUseWakeOnMotion = false` in `main.cpp` to go back
  to plain polling.
- USB serial is optional. It's on by default so `printf` and the
  `stty -F /dev/ttyACM0 1200` reflash shortcut keep working; for the "Air"
  build (no USB port) or to save a little more, configure with:

```
cmake -DPENDANT_USB_STDIO=OFF ..
```

  Without it, enter boot mode with the BOOT button.

Note that the 64 WS2812 LEDs draw some current even when dark, and only a
hardware switch on their supply can stop that.

# Tuning double-tap detection

Double-tap detection (`faces/base/DoubleTapDetector.h`) was tuned on
recordings of real taps, shaking, walking and handling. If it misses taps or
switches on its own on your pendant, record your own: with the pendant
connected over USB (USB serial build, the default), run

```
powershell -ExecutionPolicy Bypass -File tools\imu-recorder\record.ps1 -Port COM5
```

It walks through a list of motions and saves the raw 1 kHz accelerometer
data, plus every knock the firmware detected and why it did or didn't count,
to `tools/imu-recorder/recordings/`.

# Case and wiring

Models to 3D print a case: https://www.printables.com/model/1814784-pendant-case-for-waveshare-rp2350-matrix-module

**NOTE:** I provide models, sources and wiring diagrams as is. If you do not understand the dangers of li-ion batteries and how to correctly handle and wire them - do not try to implement this project. You are doing it on your own risk.

There are two options with a different size, battery capacity and wiring diagrams:

- Pro Max: Keeps the USB port for flashing and charging. Requires charging module to be added inside the case. I used simple USB charging module with removed USB port and cut off part of a board. Be sure to adjust charging current of a module to match your battery (often it requires to replace the resistor).

![Pro Max scheme](./scheme-pro-max.png)

- Air: Removes the USB port, reset button, uses smaller battery. Adds JST PH 2 mm connector to battery to use externall charger.

![Air scheme](./scheme-air.png)

# Author

Leonid / poconoco, See my YT channel https://www.youtube.com/@nocomake

Made in Ukraine
