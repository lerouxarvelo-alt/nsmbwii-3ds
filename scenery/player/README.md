# Map characters

The base map uses Wii character models and CHR0 motion from your extracted `Mario.arc`, `Luigi.arc` and `P_rcha.arc`. The optional native-size sheets fit both avatars in the same 256 × 512 texture budget as the regular map. Only the current character's texture is resident. Rows 416–511 remain available for flags, doors and the airship.

From the project root, use the normal build environment for `NSMBW_OBJECT`, `NSMB2_POWERUPS` and `NSMB_DUAL_OUT`. Run these commands if building the sheets separately.

```text
python3 scenery/player/atlas.py
python3 scenery/player/atlas.py --actor Luigi
python3 scenery/player/hero.py
python3 scenery/player/test_hero.py
```

The generated files under `NSMB_DUAL_OUT/scenery/hero` are private local assets. Keep the images, generated table, object archives and helper programs out of source control.

Each of the six outfits uses two idle poses and four steps plus two jump poses per facing. A side view mirrors to face left. A shared crop covers the full silhouette of both characters, including their different heights, glove positions, hats and the moving propeller. Each frame keeps its original anchor and alpha coverage. A midtone adjustment compensates for the dark unlit render before ETC1A4 compression. The shadow stays on the path and narrows in flight. The animation uses selected poses from the source models. It does not run a live skeletal rig on the map.

For a custom build, enable `TWIN_HERO_MOTION` for both layout generation and game code. Pass the map painter to `hero.cjs` in the map character texture step. Copy `HeroMotion.hpp` and the matching `HeroData.inc` to the compiler's source directory. Include the header before `drawParty`. After calculating the form, call `hero_motion::draw(p,x,y,height,form,power==3)` in place of the old frame selection, blit and shadow. Keep the existing warning bubble. If disabled, retain the original map character drawing and texture generation together. The host tests check both values of `TWIN_UNLOCKS`.
