/* What the game's runtime asks of the library for an upscaler (FSR, XeSS). Plain C: both sides include it. Only the 64-bit Windows library has the function `mad2_upscale`. */
#pragma once
typedef struct Mad2Upscale {
    unsigned size;                          /* of this struct */
    unsigned kind;                          /* 1 = FSR (AMD's library decides which version the card gets), 2 = XeSS, 3 = DLSS, 9 = none: the picture goes through Direct3D 12 and back, for tests */
    void *color, *depth, *moved;            /* IDirect3DTexture9: the picture, its INTZ depth, the vectors of what moved by itself (old place minus new one, white = did not) or null */
    void *out;                              /* IDirect3DSurface9 of w x h, a render target */
    unsigned rw, rh, w, h;
    float reproject[16];                    /* where a point of this picture (clip space) was in the last one, as the TAA program takes it */
    float jx, jy;                           /* the offset this picture was drawn with, in its pixels, y down */
    float ms, nearz, farz, fov;             /* time since the last picture; the camera (fov: up and down, radians) */
    unsigned reset;                         /* 1 = the last picture has nothing to do with this one */
    unsigned view;                          /* 1 = show the motion vectors instead, for tests */
} Mad2Upscale;
/* returns null and does nothing if it cannot (the reason is in the log once), else the name of what drew, e.g. "FSR 3.1.5" */
typedef const char *(*Mad2UpscaleFn)(void *device9, const Mad2Upscale *);
