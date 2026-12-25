# How much survives a small grid?

[中文](gallery.zh-CN.md) · [Home](../README.md) · [Input credits](ASSETS.md) · [Machine-readable settings and hashes](gallery.json)

The previews are enlarged with nearest neighbor. Each row holds the input and framing constant. We vary one aspect at a time. These examples show trade-offs, with no overall quality score.

## Resolution

All three use the same 24-color palette, derived once with the red panda at 64 pixels on its long side. At 24 × 16, patches of fur and the eyes start to merge. At 96 × 64, more of the background returns as well.

| 24 × 16 | 48 × 32 | 96 × 64 |
|:--:|:--:|:--:|
| ![24 × 16](compare/size-24.png) | ![48 × 32](compare/size-48.png) | ![96 × 64](compare/size-96.png) |

## Color budget

Keep the pilot at 48 × 32. Let the same adaptive method select a palette for each limit. Watch the scarf and the light on the cheek.

| 4 colors | 8 colors | 16 colors | 32 colors |
|:--:|:--:|:--:|:--:|
| ![4 colors](compare/colors-4.png) | ![8 colors](compare/colors-8.png) | ![16 colors](compare/colors-16.png) | ![32 colors](compare/colors-32.png) |

## Detail strength

All three images use the same palette of up to 24 colors at 48 × 32. Line protection is off. A detail value of 0 averages in OKLab before palette mapping. Look at the eyelids and the nose. Increasing detail also makes fur busier.

| 0% | 50% | 100% |
|:--:|:--:|:--:|
| ![0%](compare/detail-0.png) | ![50%](compare/detail-50.png) | ![100%](compare/detail-100.png) |

## Thin lines

We pick the 16-color palette once with line protection off. Both versions use this exact palette at 48 × 32 and 100% detail. Follow the cable across the sun. The stronger line costs extra contrast along some roof edges.

| Off | On |
|:--:|:--:|
| ![Off](compare/lines-off.png) | ![On](compare/lines-on.png) |

## Fixed palettes

The lake is 64 × 43 in each image. Fixed palettes constrain the available hues and their number. The examples show how the mood changes across different color budgets.

| Dusk · 6 | Mint · 8 | Berry · 8 | Gray · 4 |
|:--:|:--:|:--:|:--:|
| ![Dusk · 6](compare/dusk.png) | ![Mint · 8](compare/mint.png) | ![Berry · 8](compare/berry.png) | ![Gray · 4](compare/mono.png) |

## Sampling methods

The tram uses unrestricted RGB at 48 × 32 in all three cases. Nearest neighbor samples the cell center. Area averaging uses OKLab area means. The last result uses the default detail setting, with the extra line pass off. Fine overhead wires can still disappear.

| Nearest neighbor | Area average | Structure-aware |
|:--:|:--:|:--:|
| ![Nearest neighbor](compare/nearest.png) | ![Area average](compare/area.png) | ![Structure-aware](compare/structure.png) |

## All eight inputs

The studio uses these settings when you open an example from the gallery. [Reproduce locally](reproduce.md).

| Original | Output | Look for |
|:--:|:--:|:--|
| ![Red panda](../web/gallery/panda.png) | ![Red panda · 64 × 43 · 32](gallery/panda.png) | **Red panda**<br>64 × 43 · 32 colors<br>Watch the fur around the ears and the pinpoint of light on the nose. |
| ![Alpine dawn](../web/gallery/lake.png) | ![Alpine dawn · 80 × 53 · 24](gallery/lake.png) | **Alpine dawn**<br>80 × 53 · 24 colors<br>Compare the ridgeline, the tree line and the reflection. |
| ![Into the wind](../web/gallery/pilot.png) | ![Into the wind · 48 × 32 · 16](gallery/pilot.png) | **Into the wind**<br>48 × 32 · 16 colors<br>Look at the goggle reflections and the edge of the scarf. |
| ![Sunlit tram](../web/gallery/tram.png) | ![Sunlit tram · 72 × 48 · 24](gallery/tram.png) | **Sunlit tram**<br>72 × 48 · 24 colors · lines<br>Wires and window frames can still break at small sizes. |
| ![Starlight elixir](../web/gallery/elixir.png) | ![Starlight elixir · 40 × 40 · 16](gallery/elixir.png) | **Starlight elixir**<br>40 × 40 · 16 colors · lines<br>Empty pixels cost no colors. Look at the cork and the red cord. |
| ![Chelsea](../web/gallery/chelsea.png) | ![Chelsea · 56 × 37 · 24](gallery/chelsea.png) | **Chelsea**<br>56 × 37 · 24 colors<br>Fur can look speckled when details are pushed too far. |
| ![Coffee break](../web/gallery/coffee.png) | ![Coffee break · 48 × 32 · 16](gallery/coffee.png) | **Coffee break**<br>48 × 32 · 16 colors<br>Look for the curve of the rim and the reflections on the spoon. |
| ![Sunset cable car](../web/gallery/cable.png) | ![Sunset cable car · 48 × 32 · 16](gallery/cable.png) | **Sunset cable car**<br>48 × 32 · 16 colors · lines<br>Enable line protection and follow the cable across the sky. |
