#ifndef GAME_PHYSMSG_H
#define GAME_PHYSMSG_H

// Physics message ids: AppendPhysMsg(id, ...) in the physics, RegisterEventHandler(handler, id) where they are
// handled. Named after their handlers or the event they carry.
enum PhysMsg {
    kPhysMsgSpark = 0,                    // HandleSparkEvent (sparks.cpp)
    kPhysMsgImpact = 1,                   // ProcessImpactEffects (sparks.cpp)
    kPhysMsgExplosion = 2,                // HandleExplosionEvent (sparks.cpp)
    kPhysMsgPgfx = 3,                     // pgfx_handler (pgfx.cpp)
    kPhysMsgBackfire = 4,                 // a BackfireEvt (fire.cpp)
    kPhysMsgTrailSurface = 5,             // HandleTrailSurfaceInteraction (trail.cpp)
    kPhysMsgFence = 6,                    // HandleFenceEvent (fence.cpp)
    kPhysMsgGlassShard = 7,               // HandleGlassShardEvent (sparks.cpp)
    kPhysMsgPaintSplat = 8,               // HandlePaintSplatEvent (sparks.cpp)
    kPhysMsgFire = 9,                     // HandleFireEvent (fire.cpp), a TorchFire
    kPhysMsgEmitterSpawn = 10,            // HandleEmitterSpawnEvent (partemit.cpp)
    kPhysMsgEmitterFx = 11,               // HandleEmitterFxEvent (partemit.cpp)
    kPhysMsgStaticObjectVisibility = 12,  // UpdateStaticObjectVisibility (trackobj.cpp)
    // a jump boost: HandleCameraZoomEvent (cammgr.cpp), HandleJumpBoostFireEvent (fire.cpp)
    kPhysMsgJumpBoost = 13,
    kPhysMsgBoostFire = 14,               // HandleBoostFireEvent (fire.cpp)
    kPhysMsgStuntPower = 15,              // a StuntPowerEv (stuntpart.cpp)
    kPhysMsgStuntReentry = 16,            // StuntReentryHandler (stuntpart.cpp)
    kPhysMsgStuntSpark = 17               // a StuntSparkEv (stuntpart.cpp)
};

#endif
