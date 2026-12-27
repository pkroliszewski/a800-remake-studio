# Architecture and frame lifecycle

## Authoring and playback

During authoring, capture representative frames and identify observable signals. Record the rules and replacement images in a package. Validate and compile them on the host. During playback the emulator executes the cartridge and the renderer consumes observations. Keep expensive analysis outside the emulation loop.

| Boundary | Input | Responsibility |
| --- | --- | --- |
| Adapter | CPU events, memory, display and P/M state | Associate observations with completed frames |
| Package compiler | Manifest, scene description, PNG files | Validate paths, geometry, budgets and rule references |
| Runtime | Plan, native raster, valid observations | Select layers, variants and animation phases |
| Compositor | Resolved art, coverage, colors | Restore eligible pixels, clip and blend at 4× |
| Presentation | Completed image and transition history | Present the frame and optionally record local evidence |

## One frame

1. The emulator executes 6502 instructions and advances device timing. The observer records relevant writes and rendered P/M occupancy.
2. Frame presentation increments the counter. A store belongs to the displayed frame only if `event_frame + 1 == current.frame`. An absent observation remains distinct from zero.
3. The adapter snapshots requested RAM cells and constructs the frame. The native raster remains available for evidence and fallback.
4. The preparation pass restores selected source inks. The drawing pass expands the raster and applies layers in package order. Later layers can occlude earlier ones.
5. The live path applies transitions. Replay uses the same scene compositor with captured inputs. A capture has no preceding fade history.

## Interactive presentation

The SDL adapter starts a single session after emulator initialization and before the first CPU step. The splash and menu pump window events without stepping the machine. The local PNG is the dark-background export of the README artwork. Headless runs using SDL dummy or offscreen, explicit native runs, validation and replay bypass this presentation.

The two live paths synchronously render into the existing 4× artwork buffer. The controller in `adapters/atari800/presentation.h` checks the frame, room generation, observations and renderer result before selecting pixels. A separate nearest-neighbor surface and reusable blend buffer keep the original and the wipe out of the capture format. The same source coordinates are used for both sides. The first complete scene starts a two-second left-to-right wipe immediately. A smooth blend spans 25% of the viewport, so each column transitions over 400 ms.

The controller keeps manual intent separate from visible phase. Hidden windows and modal pauses stop its monotonic clock. A discontinuity cancels an unfinished wipe. After the first successful reveal or manual activation, the startup controller stops selecting frames. Only a manual choice changes the view. The package owns subsequent transitions, including during resets. Map history is collected even during startup, so the first room change can fade from the last composed frame. Use `-antic2-debug` for phase changes (0 original, 1 arming, 2 reveal, 3 enhanced) and readiness diagnostics. No timeout authorizes an incomplete frame.

## Loss of information

A final pixel cannot identify all objects behind it. A color key cannot recover hidden terrain. Use masks, measured priorities and independent map data when possible. A transparent PNG exposes the existing destination, so restore the underlying image before drawing a replacement. Preserve native output for unknown patterns.

## Extension policy

Keep game-specific addresses, artwork and semantics in packages. A new behavior belongs in the runtime when it can be expressed as a reusable operation with a bounded cost and a synthetic test. Validate it in both the compiler and loader, version the plan and test older inputs. See [scene4](scene4.md) and [migration](migration.md).
