# Hardware

**A concept. No part of it has been built, printed or measured.** All pictures are computer pictures of the model in this folder. Chips are blocks with the sizes of their datasheets. Coils, small parts, the lamp switch and the protection chip have assumed sizes. There is no circuit board layout yet.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/pictures/turn-dark.webp">
  <img alt="The thin ring turns once around itself" src="../docs/pictures/turn-light.webp">
</picture>

## Two rings

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/pictures/pair-dark.webp">
  <img alt="The thin titanium ring next to the thicker dark measuring ring" src="../docs/pictures/pair-light.webp">
</picture>

Left: the thin ring, 6.09 x 2.28 mm. Right: the measuring ring, 8.5 x 3.0 mm, which comes first. The [specification](../docs/specification.md) says why.

## Inside

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/pictures/exploded-dark.webp">
  <img alt="The thin ring taken apart: resin with gold pads, board, battery, titanium" src="../docs/pictures/exploded-light.webp">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/pictures/cutaway-dark.webp">
  <img alt="The ring cut in half, with battery and board" src="../docs/pictures/cutaway-light.webp">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/pictures/electronics-dark.webp">
  <img alt="The flexible board with its chips" src="../docs/pictures/electronics-light.webp">
</picture>

## Light

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/pictures/colours-dark.webp">
  <img alt="Two rings: one with green lamps, one with red lamps" src="../docs/pictures/colours-light.webp">
</picture>

Green while the hand moves. Infrared and some red while it is still, and infrared is invisible: the ring looks dark most of the night. Two lamps at 45 degrees and two photodiodes at 15 degrees give paths of 30 and 60 degrees on every flash. A shallow groove in the edge shows where the sensors are.

## Cradle

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/pictures/cradle-dark.webp">
  <img alt="The ring on its cradle" src="../docs/pictures/cradle-light.webp">
</picture>

A post fills the ring, so no finger can be in it while it charges. A clip holds it, without a magnet. See [patents](../docs/patents.md).

## Finishes and sizes

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/pictures/finishes-dark.webp">
  <img alt="Three finishes: plain, black and warm titanium" src="../docs/pictures/finishes-light.webp">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/pictures/sizes-row-dark.webp">
  <img alt="Eight rings, US size 6 to 13" src="../docs/pictures/sizes-row-light.webp">
</picture>

Finishes are ideas. No coating has been chosen or tested on skin. Sizes are US 6 to 13.

## The model

| File | What it is |
|---|---|
| [`step/thin.step`](ring/step/thin.step), [`step/measuring.step`](ring/step/measuring.step) | Both rings with all parts, US size 10 |
| [`step/cradle.step`](ring/step/cradle.step), [`step/pins.step`](ring/step/pins.step) | Cradle and spring pins |
| [`ring.py`](ring/ring.py) | Builds everything and checks it. Takes the sizes from [`ringcalc`](../tools/ringcalc) |
| [`render.py`](ring/render.py) | Makes the pictures, with Blender |

```sh
pip install cadquery
python hardware/ring/ring.py                      # about a minute. Ends with "fits", or names the parts that overlap
cd hardware/ring
blender -b -P render.py -- hero light,dark 1600 80  # views: see set_up() in the file
```

What the check proves: no two parts share space, the outside has the size we claim, and the cell has room to swell. What it does not prove: that the walls are strong enough, that the parts can be soldered this close, or that the antenna works inside metal.

The diagrams in the documents come from [`tools/figures.py`](../tools/figures.py), which takes its numbers from the calculation.
