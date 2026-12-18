# World map rendering

The host renderer reads the supplied Wii meshes at their authored coordinates. It uses their normals, textures, UVs and vertex colors, directional soft shadows, and pairs of depth horizons to darken concave corners. World 9 uses the original floor facets and road coverage for the bevel and star glow. Both output resolutions use the same camera, visibility passes and 4×4 antialiasing grid.

Run `python3 scenery/render.py` for ordinary maps. If route events are enabled, also run `python3 scenery/routes/route_art.py`. For mountain growth, follow with `python3 scenery/growth/growth_art.py`. Keep the same feature variables across these runs. Check the result with `python3 scenery/test_lighting.py`, adding `--routes` or `--growth` for enabled features.

Look under the configured output directory in `scenery/`. Start from `out/Wn` where n is the world number. For animated routes use `routes/BaseN` in worlds 1, 2, 3, 6, 7 and 8. When pipe growth is active use `growth/Base6` in world 6. The vine and switch animations draw over these backgrounds. Keep node coordinates in units of the ordinary map image.

| Suffix | Encoding |
| --- | --- |
| `.png` | Ordinary RGB plate |
| `@2x.png` | RGB plate at twice the width and height |
| `Motion@2x.rgba` | Raw RGBA8 coverage for water, foliage, clouds and lava in that order |
| `Far@2x.r8` | Raw unsigned byte of parallax weight from 0 for fixed scenery to 255 for distant scenery |

Both raw files have the dimensions of the 2× image and no header, in top-down row order with no padding. Lava occupies the fourth channel. Treat all four channels as independent data. Keep cloud motion subtle on World 7 where platforms are made of clouds too. Use the far mask for shallow parallax, since a single plate cannot fill disoccluded pixels. Always rebuild sidecars with their matching plate.
