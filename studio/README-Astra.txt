MXB FPV Drone Studio — by insane

WEBSITE
Upload index.html to the document root of fpv.mxb-mods.com, replacing the existing page after making a backup. No build step, dependencies or CDN assets are required.

INCLUDED
9 drone designs; 8 colour presets; landing gear, GPS, bumpers, canopy, battery rails and front light bar; English interface and game instructions; JSON project import/export; local browser autosave.

The presets folder contains a model.h for each default design. Copy only the selected model.h into the plugin source. Studio projects do not import directly into the game. Custom geometry requires rebuilding the plugin. Match the F8 colours and equipment using the comment inside the exported parts() function.

MXB-FPV-Presets.json contains all 9 defaults and can be loaded in Studio. Legacy three-design JSON files are supported.

CHECKS
All 9 designs generate finite geometry and valid project data. Legacy project migration checked. All 9 generated headers pass C++17 syntax checks with stubbed game and OpenGL APIs. Actual MX Bikes rendering and Windows plugin build are not tested here. Browser visual testing was unavailable in this environment.

SOURCE
Based on the page retrieved from https://fpv.mxb-mods.com on 18 December 2026. Controls/install instructions checked against https://github.com/dmkrtz/mxb-fpvdrone/blob/master/README.md. The website has not been deployed automatically.
