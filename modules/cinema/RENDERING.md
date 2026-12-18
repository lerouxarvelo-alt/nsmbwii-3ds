# Movie rendering

The offline renderer reads the private movie archives and animation tables from `NSMBW_MOVIE`. Use the original `MovieDemo` directory or a staging directory containing the same inputs. Place `effect_wnmario_demo.breft` in that directory or in a sibling `Effect` directory. Include `effect_wnmario_demo.breff` for the original particle timings. Without the optional emitter archive the renderer uses the basic effect cues.

Set `NSMB_DUAL_OUT` to a writable build directory. Keep intermediate stages and generated streams private. Run the commands from the kit root with the same Python and C++ toolchain as the kit.

## Preview a shot

```
python3 modules/cinema/film.py --scene Opening --preview 112 490 1100 2826
```

Find `shot*.ppm` files under `opening` in the build directory. Each number is a 60 Hz source tick. Use even numbers for the frames seen in the 30 fps movie. The other reel names are `Ending` and `Epilogue`. The final black hold in the epilogue follows the disc's animated black plane and camera cut.

The optional `--reuse` switch skips preparing the intermediate stage. Omit it after changing source data or upgrading the renderer. Older stage files need to be rebuilt.

## Render and verify

```
python3 modules/cinema/film.py --scene Opening Ending Epilogue --mute
python3 modules/cinema/test_film.py --streams-only
```

The first command builds only the three video streams. Run the complete kit build for synchronized audio. To verify the source event tables, effect search order and pose determinism as well, run `python3 modules/cinema/test_film.py --streams /path/to/encoded/reels`. The path must contain all three generated `.bin` files. The host test reuses `MovieStream.hpp` to validate every packet and checks both ETC1 encoding modes.

## World 1 opening

```
python3 modules/cinema/film.py --scene Opening --mute
python3 modules/cinema/test_film.py --opening-only --streams "$NSMB_DUAL_OUT/opening"
```

The opening reads each visibility joint and material cull state before emitting the cast. Gift wrap, lettering, icing and painted surfaces use the source material colors. The third courtyard shot brings back the static gifts.

Mario and Luigi share a mirrored half-face layout. The first MDL0 sampler scales the horizontal coordinate by two before wrapping. The PAT0 track then chooses the expression at each source tick. Keep the coordinates continuous until texture sampling so the middle of the face stays intact. The encoder gives extra weight to visible blue iris samples within these materials. This keeps the packet format and the console memory budget unchanged. The close-up checks use Luigi's turn at tick 548 and Mario's recovery at tick 1374. Separate checks cover the two blink intervals.

## Scope

The film compiler reads the authored camera cuts, skeletal motion, eyelid selections, texture transforms, mesh materials and effect textures. A software light and shadow pass generates 400 × 240 frames with nine samples per pixel. The original effect hierarchy supplies fireworks positions, timing, colour and particle lifetimes. Particle trajectories and the lighting model are approximations.

The handheld stream remains a sequence of tiled ETC1 updates. Opening, Ending and Epilogue contain 1,700, 1,986 and 970 displayed frames respectively. A full refresh occurs every 60 displayed frames. No additional shading runs on the console.
