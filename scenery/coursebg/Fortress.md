# World 1 Castle backgrounds

Run `fortress.build()` in the coursebg build environment after staging the six files listed in `fortress.ARCHIVES`. The returned tuple contains three BCRES paths in area order. Run `test_fortress.py` against that output. No additional video files, emulator, audio cues or hooks are needed by the builder.

| Area | Wii source pair | Gold donor | Course alias | Camera |
|---|---|---|---|---|
| 1 | 4002 | Shiro_Yogan | WCastleFire | 496 × 297.6 after entrance |
| 2 | 2A02 | Boss_Normal | WBrickCourt | 412.8 × 247.68 |
| 3 | 3402 | Shiro | WKeep | 496 × 297.6 |

Use the same aliases in Weather.hpp for environment lookup. Keep the native Gold start and battle rooms unchanged when the Wii campaign is inactive. In the existing DistantViewMgr setup use the alias-specific branches in `camera.txt`. In the camera update include the 0x118 guard in `bounds.txt`. Allow the same opening camera easing as for 1-3 only in the first area.

## Source alignment

- Area 1 covers x224–8384 and y256–576. The columns with lamps repeat every 720 units. Five stone arches fit within the same interval. The projected X rates relative to player scrolling are 1/4, 3/16 and 1/8 for the lamp, arch and brick depths. The corresponding native joint scales are 3/4, 13/16 and 7/8. The two smoke cards use the donor's moving texture transforms and the Wii alpha mask. The entry fixture places the torch center near screen x118 when approaching the first gear. Sampling the brick behind it gave mean RGB (43,34,34) on the handheld renderer and (47,37,33) in the Wii capture.
- Area 2 covers Wii x1568–3024 and y1408–1632. The original room center (2768,1520) maps to (672,−432) in Gold world axes, with the floor plane at −496. The raised room spans x496–848. The source art tracks at 7/8 of horizontal camera motion and remains fixed vertically. Slide gently from Gold's trigger near x480 to lock the view at x672 as the controller center reaches x624. The scenery anchor is x512 + (targetX−672)/8, y−496. The approach has its own 720-unit extension. A final 16-unit mirrored strip under the floor covers the taller handheld viewport.
- Area 3 covers Wii x256–816 and y288–560. The stone shaft, spikes and rear blocks remain static. The back wall covers 560 × 320 around the native model center (160,96).

## Local verification

The automated checks validate source rows, model dictionaries, stereo texture footprints, mesh bounds and preservation of the second Boss_Normal model. The isolated old-model emulator profile used Small Mario on a v2 campaign checkpoint, picker disabled. Tests started the stage normally or temporarily moved A1 entrance zero near the relevant pipe or door. The door and pipe transitions were performed by the game.

The guide recording does not visit the bonus pipe. Its background was verified against the original scene records and by entering the live converted room. Tone, depth grouping, glow and smoke are calibrated to the handheld materials. Terrain collision, gear behavior, Larry, his floor and the foreground rails are outside this background module.
