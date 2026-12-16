#pragma once
// Interface between the resident loader (mxb_fpvdrone.dlo) and the hot-reloadable
// core (mxb_fpvdrone/fpvdrone_core.dll). The loader owns everything that must
// outlive a reload: game hooks, the camera code hook, controller routing and the
// race data from the plugin interface. Bump CORE_ABI on any change here.
#include "race_feed.h"
static constexpr unsigned CORE_ABI=4;   // 4: Frame3D::fovScale (a core also runs on a loader with ABI 3, without FOV control)
struct Camera {                 // shared with the camhook code hook (main pass)
    float world[16];            // drone camera world matrix, game layout
    float game[16];             // last game camera (written while not overriding)
    bool override_,gameValid,installed;
};
struct Frame3D {                // captured from the game's GL calls each frame
    float proj[16],sun[3];
    bool haveProj,haveSun;
    bool hideUi;                // core -> loader: make the game's 2D UI invisible this frame
    float fovScale;             // ABI 4, core -> loader: main view frustum scale (0/1 = the game's FOV, >1 wider)
};
struct Persist {                // drone state carried across a core reload
    bool valid,enabled,hideHud;
    int savedMode;              // game camera mode before the drone (-1 none)
    float eye[3],heading,pitch,bank,velocity[3];
    int chaseMode,chaseId;bool useLine;float offSide,offUp,offFar;
};
struct Host {
    unsigned abi;
    const wchar_t* root;        // plugins\mxb_fpvdrone
    void (*log)(const char*);
    bool (*readRace)(race::Frame*,race::Segment*,unsigned,int);
    int (*riderName)(int,char*,int);
    int (*padRoute)(int);       // 1 flight, 0 release; returns polls suppressed or -1
    bool (*camInstall)();
    void (*camRemove)();
    Camera* camera;
    Frame3D* frame3d;
    Persist* persist;
    const volatile int* stage;  // 0 menu, 1 event (spectating / replay), 2 riding (RunStart..RunStop)
};
struct Core {
    unsigned abi;
    void (*frame)(HDC);         // per SwapBuffers, GL context current
    void (*detach)();           // before unload for a reload: save state, keep the drone flying
    void (*shutdown)();         // game exit: drone off, everything restored
    bool (*enabled)();
};
using GetCoreFn=const Core*(*)(const Host*);
