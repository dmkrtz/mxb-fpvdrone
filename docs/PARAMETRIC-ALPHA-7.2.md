# Alpha 7.2: native parametric Studio models

This is the **1.4.0-alpha.7.2 test build**, not a stable updater release. The stable `FPV_VERSION` remains 1.3.2 so the existing MXB-UI update channel is not republished or replaced. Build-only artifacts are unsigned and installed manually into a test copy of MX Bikes.

## Install and test

1. Close the game and back up your test copy's `plugins/mxb_fpvdrone.dlo` and `plugins/mxb_fpvdrone/fpvdrone_core.dll`.
2. Extract the test package into that test copy's `plugins` directory. Keep both the loader and core folder. The package includes 18 example JSON files under `mxb_fpvdrone/drones`.
3. Start MX Bikes, enter a track, open F8 → Design → Load drone, and select `falcon.json`, `orbit.json`, `titan.json`, etc.
4. From Studio, **Save project** exports `mxbfpv2-parametric` for this build. The current Studio `Download for game` compatibility export is still mxbfpv1 for older plugins; it is not needed for Alpha 7.2's native path.
5. Check appearance from front/side/top, rotor direction and independent heights, pusher/8-motor configurations, camera pan/tilt limits, LEDs, transparent parts, hidden groups and 1:1 physical scale. Test disarming/spin-down and F8 preview fitting of the largest models.
6. Reload an original mxbfpv1 file and verify its original appearance, camera bindings and live reload still work.

The new model is parsed once; geometry is cached and only transforms/lighting/rotor overlays change while drawing. No GLB, OBJ, Blender, vertex-list imports or external textures are introduced. All 13 Studio primitives are generated with the reference low segment counts. Parent transforms support XYZ rotation, scale and mirroring, with inverse-transpose normals. Parametric geometry uses real millimetres without the legacy quad's implicit 1.2 enlargement.

Gimbal pivot groups follow the current drone camera: X applies negative camera uptilt to the authored X pose, Y follows camera pan, Z retains its authored pose; each is clamped to its declared limits. Rotor geometry retains 2–5 authored blades, radius, per-node height and direction. High-RPM discs fade in at each rotor's own pivot. The native path does not flatten heights, merge coaxial motors or voxelize shells.

## Tests and limits

- `parametric_test`: validates/caches models without OpenGL; loader checks bytes, schema fields, numeric bounds, materials, positive dimensions, section ordering, hierarchy cycles/depth, animation types and a 20,000 solid-triangle safety ceiling.
- `node tests/check_parity.mjs <path-to-parametric_test>`: 18 Studio models plus 13 transformed/mirrored primitives compared to golden bounds, local position/normal sums and triangle counts generated from the Studio reference. Nine original files and eight malformed-input rejection cases are included.
- `parametric_draw_test`: exercises the actual native drawing function with a checked mock GL sink and clock. It verifies finite vertex submissions, normalized normals, rotor animation/discs and restoration of scale/alpha state across 18 models.
- The Windows build also runs the existing controller-routing test and loads the compiled DLLs to check required exports and the core null-host guard.

The renderer test is **not a live MX Bikes or real-GPU test**. Flight, graphics-state interaction, frame time with multiple drones, and actual multiplayer visuals still require the installed test build. Triangle targets remain provisional.

## Online models / relay

The repository's relay model validator now accepts the parametric renderer subset and strips editor-only metadata. Existing authorization, room isolation, upload limits and model hashing remain unchanged. The production relay must be deployed with this validator before parametric models can be exchanged online. This build task does not restart or change a production relay. Old clients cannot decode the new format and will show their existing fallback drone.

The relay retains its existing 64 KiB model cap; the client loader allows 256 KiB. All 18 examples fit both. The relay uses a conservative geometry-cost upper bound and may reject extreme advanced constructions that the client accepts. Source-only materials/options/motor metadata are not needed by remote rendering: node hierarchy, parameters, materials/HEX and animation descriptors are authoritative.

## Implementation

`rtmodel.h` retains the v1 parse/draw path and dispatches the new format to `parametric_parse.h`. `parametric_geometry.h` is platform-independent and contains the generated mesh, TRS/normal math and animation matrices. `parametric_draw.h` consumes cached triangles through the same OpenGL/software-lighting infrastructure as model.h, with an emissive LED path and a second pass for alpha/rotors. The F8 design UI reports non-group part counts and sizes the preview to the loaded native model.

Studio reference: https://fpv.mxb-mods.com/next/FORMAT-PARAMETRIC.md . Fixtures pin the implementation tested for this build; subsequent schema revisions require explicit updates. No stable release or signed updater manifest is generated by Build only.

## Local cross-build validation

While the GitHub connection was read-only, loader and core were also cross-compiled with Zig 0.12.0 / Clang for Windows x64 GNU. The resulting Windows executables passed controller routing, the 40-file parser set, 18-model mock drawing and actual DLL load/export checks under Wine 8.0. A separate optional `windows_gl_smoke` rendered six models through a real WGL context (Mesa llvmpipe), with non-background pixels and no GL errors. Captures are in `docs/alpha72-render-checks`. This is a Windows API/software-OpenGL smoke test, not an installed MX Bikes session or a performance measurement.

The cross-build is labelled separately from the preferred MSVC Actions artifact. Never distribute it as a stable updater release. The source branch/workflow supports the ordinary MSVC build once repository write permission is available.
