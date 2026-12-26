# Camera motion blur (blur.h)

Setting: F8 > Camera > Image > Motion blur (`mb_on`, off by default), strength `mb_strength` (0 to 5x), shutter angle `mb_shutter` (0 to 720 deg, 180 like film).

- Hooked in `overlay()` (core.cpp) before shadow, drone model and OSD, which stay sharp. The game's own 2D UI is hidden while the drone flies (hideUi).
- The picture on screen is copied (`glCopyTexSubImage2D`) and drawn back through a 16-tap shader. The camera motion of the last frame (`drone::drawnView` against the frame before) times the shutter fraction gives the smear, symmetric around the frame.
- Rotation (roll, pan, tilt) is exact per pixel. Translation uses a guessed depth: rays pointing down hit the ground (camera height from `ground::floorAt`), everything else 25 m. A depth-based version (reprojection with the depth buffer, `depth.h`) is the next step.
- The followed / watched / locked rider (`chase::mode`, `chase::id`) is excluded: no smear within 2.5 m of him, full effect from 6 m. Otherwise the pan that tracks him smears him like the background.
- The camera motion of each frame is smoothed (rates over ~50 ms) so the amount does not flicker from frame to frame.
- Nothing is copied or drawn while the camera is practically still. If the copy fails (GL error) the effect switches itself off for the session (log line `blur:`).
- Built and checked offline; not yet confirmed in a game run.
