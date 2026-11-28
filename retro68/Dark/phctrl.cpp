// Thief PPC: src\physics\phctrl.cpp (Dromed.exe module phctrl.obj),
// velocity control: the model is pushed towards the wanted velocity along
// its facing's axes, as fast as the friction under it allows.

#include "phmod.h"

#include <math.h>

static inline float Dot(const mxs_vector &a, const mxs_vector &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Dromed.exe 0x005136B0 (cPhysCtrlData::SetControlVelocity(int, float, float))
void PhysCtrlSetVelocity(sPhysModel *model, int axis, float speed, float rate)
{
    model->ctrl.velControlled = TRUE;
    model->ctrl.axis[axis] = TRUE;
    model->ctrl.speed[axis] = speed;
    model->ctrl.velocityRate = rate;
}

// Dromed.exe 0x00513770 (cPhysCtrlData::StopControlVelocity(int))
void PhysCtrlStopVelocity(sPhysModel *model, int axis)
{
    sPhysCtrl *ctrl = &model->ctrl;

    ctrl->axis[axis] = FALSE;
    ctrl->speed[axis] = 0.0f;
    if (!ctrl->axis[0] && !ctrl->axis[1] && !ctrl->axis[2]) {
        ctrl->velControlled = FALSE;
        ctrl->velocity.x = ctrl->velocity.y = ctrl->velocity.z = 0;
    }
}

// Dromed.exe 0x005137C0 (cPhysCtrlData::ControlVelocity)
void PhysCtrlControlVelocity(sPhysModel *model)
{
    sPhysCtrl *ctrl = &model->ctrl;
    mxs_vector ctrlAccel;
    float friction, rate, mag, dp;

    if (ctrl->axis[0] || ctrl->axis[1] || ctrl->axis[2]) {
        // The player's facing: the model's heading and the head's pitch.
        float h = model->heading * (3.14159265f / 180.0f), p = model->headPitch * (3.14159265f / 180.0f);
        mxs_vector axes[3];
        int i;

        axes[0].x = cosf(p) * cosf(h);
        axes[0].y = cosf(p) * sinf(h);
        axes[0].z = -sinf(p);
        axes[1].x = -sinf(h);
        axes[1].y = cosf(h);
        axes[1].z = 0;
        axes[2].x = sinf(p) * cosf(h);
        axes[2].y = sinf(p) * sinf(h);
        axes[2].z = cosf(p);
        ctrl->velocity.x = ctrl->velocity.y = ctrl->velocity.z = 0;
        for (i = 0; i < 3; ++i) {
            if (!ctrl->axis[i])
                continue;
            ctrl->velocity.x += axes[i].x * ctrl->speed[i];
            ctrl->velocity.y += axes[i].y * ctrl->speed[i];
            ctrl->velocity.z += axes[i].z * ctrl->speed[i];
        }
    }
    // Out of water the player walks level at the full speed; climbing he
    // moves along his facing (looking up, up a ladder or rope).
    if (model->baseFriction < 0.0001f && !ctrl->axis[2] && model->climbingObj == OBJ_NULL) {
        mag = sqrtf(Dot(ctrl->velocity, ctrl->velocity));
        dp = Dot(kGravityDir, ctrl->velocity);
        ctrl->velocity.x -= kGravityDir.x * dp;
        ctrl->velocity.y -= kGravityDir.y * dp;
        ctrl->velocity.z -= kGravityDir.z * dp;
        if (ctrl->velocity.x != 0 || ctrl->velocity.y != 0 || ctrl->velocity.z != 0) {
            float len = sqrtf(Dot(ctrl->velocity, ctrl->velocity));

            ctrl->velocity.x *= mag / len;
            ctrl->velocity.y *= mag / len;
            ctrl->velocity.z *= mag / len;
        }
    }
    ctrlAccel.x = ctrl->velocity.x - model->velocity.x;
    ctrlAccel.y = ctrl->velocity.y - model->velocity.y;
    ctrlAccel.z = ctrl->velocity.z - model->velocity.z;
    if (model->baseFriction <= 0 && !ctrl->axis[2] && model->climbingObj == OBJ_NULL) {
        dp = Dot(kGravityDir, ctrlAccel);
        ctrlAccel.x -= kGravityDir.x * dp;
        ctrlAccel.y -= kGravityDir.y * dp;
        ctrlAccel.z -= kGravityDir.z * dp;
    }
    PhysGetFriction(model, &friction);
    rate = 11.0f * model->mass * friction / ctrl->velocityRate;
    if (rate > 2000.0f)
        rate = 2000.0f;
    model->acceleration.x += ctrlAccel.x * rate;
    model->acceleration.y += ctrlAccel.y * rate;
    model->acceleration.z += ctrlAccel.z * rate;
}
