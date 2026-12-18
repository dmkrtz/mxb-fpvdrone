#pragma once
// Interface between the resident loader (mxb_fpvdrone.dlo) and the hot-reloadable
// core (mxb_fpvdrone/fpvdrone_core.dll). The loader owns everything that must
// outlive a reload: game hooks, the camera code hook, controller routing and the
// race data from the plugin interface. Bump CORE_ABI on any change here.
#include "race_feed.h"
static constexpr unsigned CORE_ABI=8;   // 4: Frame3D::fovScale; 5: Camera raw copy + game FOV write (6: Host::spectate; 7: Host::event; 8: Host::net/netStart; a core also runs on loaders 3 / 4 / 5 with less)
struct Camera {                 // shared with the camhook code hook (main pass)
    float world[16];            // drone camera world matrix, game layout
    float game[16];             // last game camera (written while not overriding)
    bool override_,gameValid,installed;
    // ABI 5: the game's own field of view (shadows, culling and LOD follow it).
    float raw[128];             // loader -> core: main-pass camera object, bytes 0x000..0x1FF
    volatile long rawStamp;     // bumped on every copy
    int fovOff;                 // core -> loader: byte offset of the FOV field (0 = off)
    float fovBase,fovValue;     // in every pass whose camera holds fovBase there, write fovValue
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
    race::Spectate* spectate;   // ABI 6: rider selected in the game's spectate list
    race::EventInfo* event;     // ABI 7: server, track, rider, GUID and own race number (online relay)
    race::NetWatch* net;        // ABI 8: the game's UDP destinations (server address for the room)
    void (*netStart)();         // ABI 8: start counting them (Online switched on)
};
struct Core {
    unsigned abi;
    void (*frame)(HDC);         // per SwapBuffers, GL context current
    void (*detach)();           // before unload for a reload: save state, keep the drone flying
    void (*shutdown)();         // game exit: drone off, everything restored
    bool (*enabled)();
};
using GetCoreFn=const Core*(*)(const Host*);
