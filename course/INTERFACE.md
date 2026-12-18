# Local Wii to Gold course build

See [README.md](README.md) for environment variables, inputs and validation.

The course builder calls `tiles/tiles.py` first, then `sprites/sprites.py`, using the following Python signature in both modules.

```py
convert(stage, area, blocks, layers, ctx)
```

* `stage` is a string such as `'01-01'`, and `area` is the one-based integer within that stage.
* `blocks` holds 14 raw Wii course sections in zero-based index order. Wii sprite rows are 16 bytes followed by 4 FF bytes.
* `layers` maps integer layer indices to raw Wii bgdat bytes, including the 2-byte FF terminator.
* `ctx['zones']` is a list of editable dicts containing x, y, w, h and id. `ctx['entrances']` holds editable dicts containing x, y, id, type, zone, destarea, destid, and flags. Units follow the original course, with 16 units per tile. The builder reads these edits after both converters finish.
* The two passes write JSON-safe diagnostic information to `ctx['stats']['tiles']` and `ctx['stats']['sprites']` respectively. Optional `ctx['background']` overrides the background name and optional `ctx['extra_sprites']` adds native records.
* Tiles return a list of four Gold name strings plus a dict mapping layer numbers to converted Gold bytes with 2 FF bytes at the end. The builder exposes both through `ctx['tilesets']` and `ctx['native_layers']` for the sprite pass.
* Sprites return an iterable of native Gold 24-byte records, or concatenated native bytes with optional FF terminator. The builder sorts by zone at byte 16 and handles the load list and terminator.
* `wii.py` contains lossless U8 extraction and the raw Wii block reader, `gold.py` handles native SARC and 17-section data.

## Conversion order

The stage builder reads each source U8 archive, applies any needed finale room merge, then converts each retained Wii area. It applies boss and bonus entrance edits before tile conversion. Switch edits run after tiles and before sprites so generated blocks appear in the same layer. A sprite adapter may place JSON-safe reward diagnostics into `ctx["sprite_rewards"]`, which are exported under `spriteRewards` in the area report.

After the adapters finish, the builder inserts the linked boss gates. The transfer pass can update the entrance dicts, adjust the native actor list and add tile rows via `ctx["extraTiles"]`. Per-area changes appear in `transferAdjustments`. The builder then writes the Gold zone and background tables, imports native battle and activity rooms, derives progress paths from connected entrances, and validates the final serialized stage. `build.build(path, active=False)` returns the packed SARC bytes and an area-numbered report. `active=True` selects the red-switch state for the two affected stages.

When using locally generated distant-view models, set `NSMB_DUAL_BACKDROPS` to the directory containing `dv_*.bcres` before importing the builder. The selector matches both source layer IDs and the intended native model. The course stores just the chosen suffix. Include each selected file under `Model/Distant_View` in the same private build.
