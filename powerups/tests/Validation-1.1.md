# Wii Power-Ups v1.1.0 · USA Gold · Solo Play

## What changed

Version 1.0 could restore unrelated mesh data as spare vertices when switching away from a larger suit. A delayed draw could then use invalid bone indices and nonfinite coordinates. The loader now copies each original stream at its actual length. It fills the unused vertex space with a real vertex and clears unused indices. Model changes and course cleanup wait for earlier draws, the two rotors update at frame submission and pose updates check the current skeleton.

The menu keeps one pending selection. It waits for a change or lift to finish and cancels stale selections on timeout, cutscenes and course exit. Leaving Mega directly for some forms used to give the right ability with a Super model. The menu now waits through the native shrink before requesting those forms.

After the update, the player confirmed that 1.1 worked on a physical 3DS. All 11 installed files matched the [release manifest](../manifests/usa-gold.json) on readback. The earlier intermittent freeze left no dump. A successful play session cannot establish that this particular lockup is gone.

## Emulator checks

The runs used the local USA Gold executable and the 11 files recorded in the release manifest. Azahar ran with a separate profile. Most tests used Vulkan. A second run used the software renderer for Propeller → Penguin → Mega → Propeller. Both screens and game audio were captured from the emulator.

| Test | Result |
| --- | --- |
| All ordered switches between ten forms | 90 of 90 matched the expected power ID and the displayed rig and suit before and after the tap. Star is a timed effect and was tested separately. See [every transition](Switches-1.1.csv). |
| Rapid picker input | 96 bursts of 12 attempted choices, 128 reserve taps and 38,980 measured frames inside the bursts. No more than one consecutive duplicate top frame. A selection can be superseded or blocked. Only attempted inputs were counted. |
| Delayed input | Replayed 16 checkpoints for 310 more frames each. This included reserve catches still transforming at the checkpoint. All settled with matching models and abilities. |
| Map cycling | 100 verified round trips. This included 24 regular returns, 16 with timed reserve drops and 60 more in a single uninterrupted session. Normal loads include static frames. |
| Course completion | Played through 1-1, cleared the flag with a suit, moved to 1-2 and caught a reserve. Repeated the approach with Penguin, Ice, Fire, Super Leaf and Mini. |
| Frozen Goomba | Nine targets at five points in the lift, walk, hold and throw. All 45 ended on the requested body and ability with the action released. |
| Damage and death | Tried 24 timings around first contact. Six returned to the map after losing a life. The others kept playing. |
| Underwater | 34 paced changes and 28 rapid groups across Mario and Luigi in 1-5. Both froze a fish. The shore, underwater and cave starts used private emulator checkpoints. |
| Model checks | 84 snapshots checked for valid rigs, live stream ranges, real mesh data and rotor values. An independent asset check exercised 36 combinations of earlier indices and current vertices. |
| Propeller | A, B and neutral-direction kicks matched Fire at frame 16 in 1-2. The fixed-camera test rose 144.1 game pixels farther than 1.0 at the same frame. The measured difference depends on the situation. |
| Penguin | The dry slide rejected 84 successive native skid-cloud requests and allowed the normal dash effect. The recorded dry and surface sections had zero saturated PCM samples. |
| Practice profile | All nine slots restored in the emulator core. A fresh start also reached a level, the map and the next level. |

In the last session, the controller entered 1-1, switched among standard and custom suits, and returned to the map 60 times without reloading a snapshot. Some returns started with the picker open or a reserve item falling. The session then re-entered 1-1 and equipped Penguin. Across seven map checkpoints the same two player buffers remained allocated, the resource count stayed at 17 and the system heap free-list total stayed constant. This is evidence for those specific resources in that run. It cannot rule out a hardware hang.

The switch table uses native power IDs and an extra form ID for Fire variants. Form 0 is ordinary, 1 is Ice, 2 is Penguin and 3 is Propeller. Both endpoints had to finish changing. Each pair used a two-frame gap between menu taps and a 75-frame wait after the target tap, extended to 135 frames for Mega pairs.

## Additional checks

The native C++ suites passed under AddressSanitizer and UndefinedBehaviorSanitizer, including 200,000 mixed control frames, 72,000 randomized collision frames and 14,400 rotations. The ARM fixtures passed 20 checks and the asset and Luma checks passed 12. Fixtures exercise compiled hooks with stand-in services. They do not simulate physical 3DS scheduling.

## Repeating the hardware check

Start digital USA Gold in Solo Play. Try Mega → Propeller → Penguin, switch back to Fire, then drop and catch a reserve item. Open the picker while wearing Propeller, exit to the map, return and clear 1-1. Check a wall kick in the 1-2 cave. If a freeze returns, the most useful details are the level, last two forms, reserve item and last tap. Please keep dumps, console identifiers and game files private.
