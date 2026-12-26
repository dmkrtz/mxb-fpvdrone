# Alpha 7.2: native parametric Studio models

Historical document, written for the **1.4.0-alpha.7.2 test builds**; the parametric models are part of Stable 1.4.1 (updater release). The install and test steps below describe the old unsigned *Build only* artifacts, which are installed manually into a test copy of MX Bikes.

## Install and test

1. Close the game and back up your test copy's `plugins/mxb_fpvdrone.dlo` and `plugins/mxb_fpvdrone/fpvdrone_core.dll`.
2. Extract the test package into that test copy's `plugins` directory. Keep both the loader and core folder. The package includes 18 example JSON files under `mxb_fpvdrone/drones`.
3. Start MX Bikes, enter a track, open F8 → Drone & Menu → Load drone, and select `falcon.json`, `orbit.json`, `titan.json`, etc.
4. From Studio, **Download native (Alpha 7.2)** or **Save project** exports `mxbfpv2-parametric` for this build. The separate Studio `Download legacy (Alpha 7.1)` compatibility export is still mxbfpv1 for older plugins; it is not needed for Alpha 7.2's native path.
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

`rtmodel.h` retains the v1 parse/draw path and dispatches the new format to `parametric_parse.h`. `parametric_geometry.h` is platform-independent and contains the generated mesh, TRS/normal math and animation matrices. `parametric_draw.h` consumes cached triangles through the existing OpenGL sink with the shared native lighting contract in `parametric_lighting.h`, with an emissive LED path and a second pass for alpha/rotors. The F8 design UI reports non-group part counts and sizes the preview to the loaded native model.

Studio reference: https://fpv.mxb-mods.com/next/FORMAT-PARAMETRIC.md . Fixtures pin the implementation tested for this build; subsequent schema revisions require explicit updates. No stable release or signed updater manifest is generated by Build only.

## Local cross-build validation

While the GitHub connection was read-only, loader and core were also cross-compiled with Zig 0.12.0 / Clang for Windows x64 GNU. The resulting Windows executables passed controller routing, the 40-file parser set, 18-model mock drawing and actual DLL load/export checks under Wine 8.0. A separate optional `windows_gl_smoke` rendered six models through a real WGL context (Mesa llvmpipe), with non-background pixels and no GL errors. Captures are in `docs/alpha72-render-checks`. This is a Windows API/software-OpenGL smoke test, not an installed MX Bikes session or a performance measurement.

The cross-build is labelled separately from the preferred MSVC Actions artifact. Never distribute it as a stable updater release. The source branch/workflow supports the ordinary MSVC build once repository write permission is available.

## Matching Studio lighting (native 7.2)

Studio Quality and Native 7.2 Preview use the same source triangles and shader. Legacy Alpha 7.1 Preview remains a separate, simplified compatibility view. Use the native JSON download to preserve the Studio model. The stage floor, backdrop and its soft shadow are display aids and are not part of the in-game drone.

The native model uses a neutral light rig in **body/model coordinates**, independent of the track sun and drone heading. This intentionally keeps its finish consistent with Studio. The camera eye is converted from world metres into body millimetres for own, remote and F8 rendering. Each triangle is shaded at its transformed face centroid, with inverse-transpose transformed flat normal. An orbiting camera changes highlights in both renderers; pose, camera and rotor speed must match for image comparisons.

Inputs are linear RGB (standard sRGB decoding of HEX), normalized N and V=(eye-centroid). L=normalize(.35,.85,.4), H=normalize(L+V), sky=(.8,.86,.94), ground=(.48,.5,.53), sun=(1,.97,.92). Let d=max(0,N·L), h=max(0,N·H), v=max(0,N·V), f=N.y*.5+.5. Linear colour is:

```
base * ((ground+(sky-ground)*f)*.72 + sun*d*.8)
+ sun * specK*.25*pow(h,shin)*(d>0)
+ sky * pow(1-v,3)*(.05+.12*specK)
```

Clamp to [0,1], then encode each channel x with 12.92*x for x<=.0031308, otherwise 1.055*pow(x,1/2.4)-.055. LEDs bypass lighting and encode the linear base. Node alpha is unchanged; transparent objects and rotor overlays blend using SRC_ALPHA/ONE_MINUS_SRC_ALPHA in display colour space. The native draw temporarily disables FRAMEBUFFER_SRGB when supported and restores it, avoiding a second output conversion. The browser shader directly outputs display RGB without tone mapping. Legacy v1 lighting is unchanged.

`tests/check_lighting.mjs` compares 1,003 deterministic JS/C++ lighting cases, including transfer boundaries and LEDs. `tests/windows_gl_smoke.cpp` uses the actual native draw and common lighting with a fixed perspective camera, stopped rotors and neutral gimbal. Six Windows WGL/Mesa captures are compared to browser WebGL in `docs/alpha72-render-checks/render-parity.json`; the comparison sheet shows both outputs. Studio/native browser outputs were identical. Fewer than 0.4% of compared model-region pixels differed by more than 12/255 between WGL and WebGL; mean maximum-channel errors were below .31/255. Raster edge differences remain. This is a fixed-pose software-renderer comparison, not a claim of pixel identity inside a running MX Bikes session. Game framebuffer format, antialiasing and drivers still require the installed test.

Gimbals in flight follow the live camera pitch/pan, which can differ from Studio's neutral pose. Disable Animated gimbal and compare the same angle; F8 native preview starts at the authored neutral angle. Rotors ease toward 35 rad/s at rate 5/s and fade blades from 1 to .12, with discs from 0 to .13 opacity. These are visual preview values, not physics RPM.

To repeat the image comparison, build `tests/windows_gl_smoke.cpp` against OpenGL32/GDI32/User32 and run it with the six reference JSON paths from a writable directory. It emits `<model>.json.bmp` there. Install Python Playwright, Chromium and Pillow, then run `WGL_DIR=<capture directory> STUDIO_URL=<matching Studio URL> python tests/check_render_parity.py` from the repository. Set the Chromium executable path in that script for your machine. Captures/reports go into ignored `render-artifacts/`. CI runs the deterministic numeric lighting and geometry checks; the image comparison needs an interactive WGL graphics session and matching Studio version.
