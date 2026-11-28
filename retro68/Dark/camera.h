/* Thief PPC: src\render\camera.h: the camera (camera.c). A camera is a
 * position and facing, attached to an object or free: first person on
 * the player (the head submodel and its rotation), on another object (its
 * position), detached, tracking an object (looking at it from where it
 * is), and modes with a fixed offset (third person, the config's
 * user_camera_offset). Usable from C and C++. */
#ifndef CAMERA_H
#define CAMERA_H

#include "matrixs.h"
#include "objtype.h"

enum eCameraMode {
    kCameraFirstPerson = 0,  /* attached to the player */
    kCameraThirdPerson = 1,  /* 5 behind, 3 above, looking down */
    kCameraAttached = 2,     /* attached to another object */
    kCameraDetached = 3,
    kCameraTracking = 4,     /* looks at its object */
    kCameraUser = 5,         /* the config's user_camera_offset */
    kCameraNumModes = 6
};

/* 0x24 bytes in 1.37. */
typedef struct Camera {
    int mode;            /* +0x00 */
    float zoom;          /* +0x04 */
    mxs_vector pos;      /* +0x08 */
    mxs_angvec ang;      /* +0x14 */
    mxs_angvec ang_off;  /* +0x1A: the look offset when not on physics */
    ObjID objid;         /* +0x20 */
} Camera;

#ifdef __cplusplus
extern "C" {
#endif

Camera *CameraInit(const mxs_vector *pos, const mxs_angvec *ang, ObjID objid);   /* Dromed.exe 0x00407380 */
void CameraDestroy(Camera *cam);                                                  /* Dromed.exe 0x004074A0 */
void CameraDetach(Camera *cam);                                                   /* Dromed.exe 0x004074C0 */
void CameraAttach(Camera *cam, ObjID objid);                                      /* Dromed.exe 0x004074E0 */
void CameraSetLocation(Camera *cam, const mxs_vector *pos, const mxs_angvec *ang); /* Dromed.exe 0x00407510 */
void CameraGetLocation(const Camera *cam, mxs_vector *pos, mxs_angvec *ang);      /* Dromed.exe 0x00407550 */
void CameraSetAngOffset(Camera *cam, const mxs_angvec *ang);                       /* Dromed.exe 0x00407590 */
void CameraGetAngOffset(const Camera *cam, mxs_angvec *ang);                       /* Dromed.exe 0x004075E0 */
void CameraUpdate(Camera *cam);                                                   /* Dromed.exe 0x00407630 */
void CameraSetMode(Camera *cam, int mode);                                        /* Dromed.exe 0x004078E0 */
int CameraGetMode(const Camera *cam);                                             /* Dromed.exe 0x004078F0 */
ObjID CameraGetObjID(const Camera *cam);                                          /* Dromed.exe 0x00407900 */

#ifdef __cplusplus
}
#endif

#endif
