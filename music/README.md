# Optional Wii music

This module converts music from a locally extracted Wii disc and routes stream opens while the Wii campaign is active. The generated package contains 78 BCSTM files for 90 requests, about 232 MiB on the tested disc. Identical song and channel combinations share one output file. No Nintendo music, extracted archives or generated streams belong in the source repository.

## Build and check

Use Python 3.9 or newer. The converter uses the standard library. Set the following absolute paths before running the build.

| Variable | Use |
| --- | --- |
| `NSMBW_SOUND_DIR` | Wii `Sound` directory containing `stream/*.brstm` |
| `NSMB_DUAL_OUT` | Private output directory |
| `NSMB2_ROMFS` | Gold RomFS containing `Sound/stream/*.bcstm`, for the optional native layout comparison |

The separate `NSMBW_SOUND` setting can continue to point to the BRSAR archive for sound effects. From the campaign root, run the converter and structural checks.

```sh
python3 music/music.py
python3 music/verify.py
```

To compare complete decoded PCM, installable stream layouts, course music slots and original ARM instructions, use an existing FFmpeg installation, the unmodified decompressed USA Gold executable and a generated course report. Each comparison is optional. The course report check uses the executable's actual zone-to-stream table.

```sh
python3 music/verify.py --decode --gold --code "$GOLD_CODE_BIN" \
    --course-report "$COURSE_REPORT"
```

With `--gold`, the verifier also checks the three native stream players if `Sound/BigRedSound.bcsar` is present. The host route test requires only a C++17 compiler. It checks every alias, file-open failures, off-campaign passthrough, world selection, track changes and instrument gating.

```sh
c++ -std=c++17 -O2 music/music_host.cpp -o "$NSMB_DUAL_OUT/music/test"
"$NSMB_DUAL_OUT/music/test"
```

## Integration

- Copy the generated `$NSMB_DUAL_OUT/music/romfs/Sound/Twin` directory into the private overlay under `romfs/Sound/Twin`. The build manifest at `$NSMB_DUAL_OUT/music/music.json` lists relative paths, SHA-256 hashes, channel assignments, rates and loop points. Leave the original `Sound/stream` tree untouched.
- Put `WiiMusic.hpp` and `MusicRoutes.inc` together in the ARM compiler's include path. Under `#if TWIN_MUSIC`, include the header once at global scope after `Campaign.hpp`. The map module provides `campaign::levelKey()`. Zero selects ordinary Gold.
- With the rider feature, call `wii_music::updateRider(riding::mount.mounted())` after each rider tick and transition. Pass `false` on reset. The game thread adjusts only the drum track of a confirmed Wii replacement whose native sound ID is currently playing.
- The file-open hook tries a short path such as `rom:/Sound/Twin/C32.bcstm`. If that open fails, it retries the untouched native path. An already opened but damaged stream still needs replacing. Run the structural checks before deploying.
- Debug builds emit `musicMap` and `musicRide` in the campaign trace. The stream reader also emits `WXG music C32 ok` or `no` through the platform debug service. Some emulators filter these messages.

## House results and completion cues

Gold zone music numbers 21, 22 and 23 use the Wii minigame loop. For the result, call `wii_music::houseResult(won)` once from the main game thread after the house game resolves. The success fanfare lasts 2.08 seconds and the failure cue lasts 2.94 seconds. A scene exit can cut a fanfare short. If the results screen is brief, play the cue once after the return to the map instead.

Use `wii_music::starCoins(false)` for a newly completed set of Star Coins in a world or `wii_music::starCoins(true)` for the last set across the campaign. These cues last 2.395 and 3.741 seconds. The original fanfare handle is shared, so a newer cue interrupts an earlier one. A call outside the Wii campaign does nothing.

When the map or house code is defined before the music header, add the declarations below before that code and guard the calls with the same build option.

```cpp
#if TWIN_MUSIC
namespace wii_music {
    static inline void houseResult(bool won);
    static inline void starCoins(bool all);
}
#endif
```

The cue helper uses Gold's native `MusicTrackMgr::playTrackById` call at `0x00211694` and the dedicated fanfare handle at `SoundRelated + 0x60`. It leaves the map or course loop at `+0x2C` running. The two house cues use player 2 slots 0x52 and 0x53, and the two Star Coin cues use 0x5B and 0x5C. Those aliases apply only inside the Wii campaign. The decoy boss fanfare and harp replace Gold requests for 0x4C and 0x4D automatically, alongside the existing second-phase 0x4E and 0x4F.

## Stream format and scope

The converter preserves the original 32 kHz DSP ADPCM samples, predictor coefficients, loop states and seek histories. It writes little-endian CSTM metadata and interleaves channels to match the target Gold slot. Gold's looping streams carry a 128-sample look-ahead after the declared end. The builder encodes this guard from the loop start without changing playable samples. Gold's unused channels receive silence, and the mono switch song is duplicated to stereo.

The outdoor, underground, desert, snow and beach themes retain the original second stereo pair for riding. The Bowser finale keeps its independent two-pair transition. Stereo native slots use the first Wii stereo pair, including bonus music and the Star. The ship and ambush overrides distinguish Wii stages that share a native theme slot. Warp Cannons use the Wii outdoor song adapted to the stereo warp slot. Normal Gold, the shared title, menu and native staff-roll timing remain unchanged. The converted staff scene has a looping 32 kHz Wii song while Gold uses a non-looping 32,728 Hz cue, so that slot is deliberately excluded.

## USA Gold hook locations

| Call site | Original instruction | Purpose |
| --- | --- | --- |
| `0x0019AD60` | `EBFE93C2` | NW stream reader open |
| `0x0019ADF4` | `EBFE939D` | NW checked stream reader open |
| `0x0028B790` | `EBFAB649` | Resolve the selected world's stream name |
| `0x0028B7B0` | `EBFAB914` | Compare the current track with the remapped target |

The game uses a physical host world when opening a custom map. The two map hooks translate the song lookup and the duplicate-playback check together. Neither modifies the user's physical save slot. Validate the four call sites before applying these hooks to a local build. To diagnose an emulator build, cold-boot the profile after changing any files. A serialized state can retain the previous overlay directory.
