# How many colors does a small image need? · 小图需要多少种颜色？

[English overview](../README.md) · [中文首页](../README.zh-CN.md) · [Python / JS / C](usage.md) · [中文用法](usage.zh-CN.md)

The studio starts in Auto. Pick the grid size first. Auto estimates a count from the colors of the visible cells after sampling. It can use a short palette for a simple symbol and more shades for a detailed scene. Use a number when your display, game or physical materials have a hard limit.

工坊里先决定图要缩到多小。自动模式在采样结束后，根据可见格数和颜色分布估算用色。图标里的大块纯色通常只需要少量代表色，复杂场景可能需要更多。屏幕、游戏或实体材料有明确上限时，可以直接填写数量。

## Same settings, different subjects · 同一设置，不同画面

The numbers below count colors actually used. Each column sets the long side. All runs use full detail and leave the optional thin-line pass off. These are descriptive results from the [bundled inputs](ASSETS.md). Each gallery card also has a separate, fixed recipe for repeatable comparisons.

下表列出实际使用的颜色数量。各列表示长边的格数，均采用 100% 细节，关闭额外细线保护。数据来自[内置样图](ASSETS.md)。图库卡片另有固定参数，方便对照。两种设置下用色可能不同。

| Input · 原图 | 24 px | 48 px | 64 px | 96 px |
|---|---:|---:|---:|---:|
| [Red panda · 小熊猫](../web/gallery/panda.png) | 22 | 38 | 42 | 59 |
| [Alpine dawn · 雪山晨光](../web/gallery/lake.png) | 18 | 30 | 35 | 53 |
| [Into the wind · 迎风飞行](../web/gallery/pilot.png) | 19 | 26 | 33 | 41 |
| [Sunlit tram · 午后电车](../web/gallery/tram.png) | 24 | 49 | 64 | 64 |
| [Starlight elixir · 星光药水](../web/gallery/elixir.png) | 20 | 40 | 53 | 64 |
| [Chelsea · 切尔西](../web/gallery/chelsea.png) | 8 | 21 | 23 | 26 |
| [Coffee · 咖啡时光](../web/gallery/coffee.png) | 13 | 20 | 25 | 27 |
| [Sunset cable car · 落日缆车](../web/gallery/cable.png) | 15 | 22 | 25 | 32 |

| Auto · 自动选色 | Limit of 32 · 上限 32 色 |
|:---:|:---:|
| ![Red panda in 42 colors](compare/panda-auto.png) | ![Red panda in 32 colors](gallery/panda.png) |

Use the same 64 × 43 grid to inspect the ears, nose and leaves. Fewer colors can quiet a textured background. They can also flatten an expression or leave bands in the sky. A rare highlight may still merge when the budget runs out. The count is a heuristic and can change after cropping or resizing.

两张图都是 64 × 43 格。观察耳缘、鼻尖和树叶。减少颜色可以压低背景纹理，也可能让表情变平、天空出现色带。达到上限时，小面积高光仍可能被合并。估算值会随取景和尺寸变化。

## Selection rule · 估算方法

1. Count visible cells `N` and their quantized sRGB frequencies. Empty cells cost no colors. Preserve up to four distinct sampled colors directly.
2. Set a ceiling of `clamp(round(1.25 × √N), 8, 64)`. This ceiling is separate from the number of colors actually returned.
3. Seed separated colors in OKLab. After at least two seeds, stop when the frequency-weighted root mean square distance to the nearest seed is at most `min(0.055, 0.027 + 0.30 / √N)` and the largest distance is at most `0.10`. The ceiling still takes precedence.
4. If reduction is needed, refine the centers for five rounds, run the usual palette mapping, then pack the colors that survived.

先统计可见格的颜色与频次。全透明时返回空色板。不同颜色不超过四种时直接保留。根据可见面积计算用色上界，逐步加入离已有代表色最远的候选色。整体误差和单个最远颜色的误差均达标时提前停止，随后复用既有的五轮调整和配色流程。上述阈值用于初选，并不保证最终误差一定低于阈值。

See [the shared implementation](../native/image.cpp) and run `python scripts/check_wasm.py` to verify the table against both bindings. [复现说明](reproduce.md)。
