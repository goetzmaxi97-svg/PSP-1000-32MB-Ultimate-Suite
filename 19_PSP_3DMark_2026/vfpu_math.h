#ifndef VFPU_MATH_H
#define VFPU_MATH_H

#include <pspkernel.h>
#include <psptypes.h>
#include <stddef.h>

typedef struct {
    float x, y, z, life;
    float vx, vy, vz, decay;
    unsigned short color;
    unsigned short size;
    unsigned int pad[3];
} __attribute__((aligned(16))) VfpuParticle;

typedef struct {
    float pos[4];     /* [x, y, z, radius] */
    float vel[4];     /* [vx, vy, vz, inv_mass] */
    float rot[4];     /* Quaternion [qx, qy, qz, qw] */
    float ang_vel[4]; /* [wx, wy, wz, 0] */
    unsigned short color;
    unsigned short active;
    unsigned int pad[3];
} __attribute__((aligned(16))) RigidBody;

void vfpu_add_vec4(float * __restrict__ out, const float *a, const float *b);
void vfpu_scale_add_vec4(float * __restrict__ pos, const float *vel, float dt);
void vfpu_update_particles(VfpuParticle *particles, int count, float dt, float gravity_y, unsigned int *seed);
void vfpu_step_rigid_bodies(RigidBody *bodies, int count, float dt, float bound_xz, float floor_y, float ceil_y);
void vfpu_quat_to_matrix(ScePspFMatrix4 * __restrict__ m, const float *q, const float *pos);

#endif
