#include "vfpu_math.h"
#include <math.h>

static inline float fast_randf(unsigned int *seed) {
    *seed = (*seed) * 1664525u + 1013904223u;
    return (float)(((*seed) >> 8) & 0xFFFFu) * (1.0f / 65535.0f);
}

void vfpu_add_vec4(float * __restrict__ out, const float *a, const float *b) {
    __asm__ volatile (
        "lv.q C400, 0(%1)\n"
        "lv.q C410, 0(%2)\n"
        "vadd.q C420, C400, C410\n"
        "sv.q C420, 0(%0)\n"
        : : "r"(out), "r"(a), "r"(b) : "memory"
    );
}

void vfpu_scale_add_vec4(float * __restrict__ pos, const float *vel, float dt) {
    __asm__ volatile (
        "mtv %2, S600\n"
        "lv.q C400, 0(%0)\n"
        "lv.q C410, 0(%1)\n"
        "vscl.q C420, C410, S600\n"
        "vadd.q C400, C400, C420\n"
        "sv.q C400, 0(%0)\n"
        : : "r"(pos), "r"(vel), "r"(dt) : "memory"
    );
}

void vfpu_update_particles(VfpuParticle *particles, int count, float dt, float gravity_y, unsigned int *seed) {
    __asm__ volatile ("mtv %0, S600\n" : : "r"(dt) : "memory");
    for (int i = 0; i < count; ++i) {
        VfpuParticle *p = &particles[i];
        p->vy += gravity_y * dt;
        __asm__ volatile (
            "lv.q C400, 0(%0)\n"
            "lv.q C410, 16(%0)\n"
            "vscl.q C420, C410, S600\n"
            "vadd.q C400, C400, C420\n"
            "sv.q C400, 0(%0)\n"
            : : "r"(p) : "memory"
        );
        if (p->life <= 0.0f || p->y < -2.4f) {
            p->x = (fast_randf(seed) * 2.0f - 1.0f) * 2.2f;
            p->y = -1.6f + fast_randf(seed) * 0.4f;
            p->z = (fast_randf(seed) * 2.0f - 1.0f) * 2.2f - 4.2f;
            p->life = 0.65f + fast_randf(seed) * 0.35f;
            p->vx = (fast_randf(seed) - 0.5f) * 0.65f;
            p->vy = 0.85f + fast_randf(seed) * 1.45f;
            p->vz = (fast_randf(seed) - 0.5f) * 0.65f;
        }
    }
}

void vfpu_step_rigid_bodies(RigidBody *bodies, int count, float dt, float bound_xz, float floor_y, float ceil_y) {
    float grav = -9.81f * dt;
    for (int i = 0; i < count; ++i) {
        RigidBody *b = &bodies[i];
        b->vel[1] += grav;
        vfpu_scale_add_vec4(b->pos, b->vel, dt);

        float r = b->pos[3];
        if (b->pos[1] - r < floor_y) { b->pos[1] = floor_y + r; b->vel[1] = -b->vel[1] * 0.78f; b->vel[0] *= 0.96f; b->vel[2] *= 0.96f; }
        if (b->pos[1] + r > ceil_y)  { b->pos[1] = ceil_y - r;  b->vel[1] = -b->vel[1] * 0.78f; }
        if (b->pos[0] - r < -bound_xz) { b->pos[0] = -bound_xz + r; b->vel[0] = -b->vel[0] * 0.82f; }
        if (b->pos[0] + r >  bound_xz) { b->pos[0] =  bound_xz - r; b->vel[0] = -b->vel[0] * 0.82f; }
        if (b->pos[2] - r < -bound_xz - 4.5f) { b->pos[2] = -bound_xz - 4.5f + r; b->vel[2] = -b->vel[2] * 0.82f; }
        if (b->pos[2] + r >  bound_xz - 4.5f) { b->pos[2] =  bound_xz - 4.5f - r; b->vel[2] = -b->vel[2] * 0.82f; }

        float qx = b->rot[0], qy = b->rot[1], qz = b->rot[2], qw = b->rot[3];
        float wx = b->ang_vel[0] * 0.5f * dt, wy = b->ang_vel[1] * 0.5f * dt, wz = b->ang_vel[2] * 0.5f * dt;
        qx +=  qw * wx + qy * wz - qz * wy;
        qy +=  qw * wy + qz * wx - qx * wz;
        qz +=  qw * wz + qx * wy - qy * wx;
        qw += -qx * wx - qy * wy - qz * wz;
        float inv_n = 1.0f / sqrtf(qx * qx + qy * qy + qz * qz + qw * qw + 1e-6f);
        b->rot[0] = qx * inv_n; b->rot[1] = qy * inv_n; b->rot[2] = qz * inv_n; b->rot[3] = qw * inv_n;
    }

    for (int i = 0; i < count; ++i) {
        for (int j = i + 1; j < count; ++j) {
            float __attribute__((aligned(16))) diff[4];
            __asm__ volatile (
                "lv.q C400, 0(%1)\n"
                "lv.q C410, 0(%2)\n"
                "vsub.q C420, C400, C410\n"
                "sv.q C420, 0(%0)\n"
                : : "r"(diff), "r"(bodies[i].pos), "r"(bodies[j].pos) : "memory"
            );
            float min_d = bodies[i].pos[3] + bodies[j].pos[3];
            float d2 = diff[0] * diff[0] + diff[1] * diff[1] + diff[2] * diff[2];
            if (d2 < min_d * min_d && d2 > 1e-5f) {
                float d = sqrtf(d2), inv_d = 1.0f / d;
                float nx = diff[0] * inv_d, ny = diff[1] * inv_d, nz = diff[2] * inv_d;
                float pen = (min_d - d) * 0.5f;
                bodies[i].pos[0] += nx * pen; bodies[i].pos[1] += ny * pen; bodies[i].pos[2] += nz * pen;
                bodies[j].pos[0] -= nx * pen; bodies[j].pos[1] -= ny * pen; bodies[j].pos[2] -= nz * pen;
                float vn = (bodies[i].vel[0] - bodies[j].vel[0]) * nx + (bodies[i].vel[1] - bodies[j].vel[1]) * ny + (bodies[i].vel[2] - bodies[j].vel[2]) * nz;
                if (vn < 0.0f) {
                    float imp = -0.85f * vn;
                    bodies[i].vel[0] += imp * nx; bodies[i].vel[1] += imp * ny; bodies[i].vel[2] += imp * nz;
                    bodies[j].vel[0] -= imp * nx; bodies[j].vel[1] -= imp * ny; bodies[j].vel[2] -= imp * nz;
                }
            }
        }
    }
}

void vfpu_quat_to_matrix(ScePspFMatrix4 * __restrict__ m, const float *q, const float *pos) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;
    m->x.x = 1.0f - 2.0f * (yy + zz); m->x.y = 2.0f * (xy + wz);        m->x.z = 2.0f * (xz - wy);        m->x.w = 0.0f;
    m->y.x = 2.0f * (xy - wz);        m->y.y = 1.0f - 2.0f * (xx + zz); m->y.z = 2.0f * (yz + wx);        m->y.w = 0.0f;
    m->z.x = 2.0f * (xz + wy);        m->z.y = 2.0f * (yz - wx);        m->z.z = 1.0f - 2.0f * (xx + yy); m->z.w = 0.0f;
    m->w.x = pos[0];                  m->w.y = pos[1];                  m->w.z = pos[2];                  m->w.w = 1.0f;
}
