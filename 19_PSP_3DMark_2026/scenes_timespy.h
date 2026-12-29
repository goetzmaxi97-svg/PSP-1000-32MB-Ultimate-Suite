#ifndef SCENES_TIMESPY_H
#define SCENES_TIMESPY_H

void ts_scenes_init(void);
void ts_scenes_free(void);

void ts_demo_update(float dt);
void ts_demo_render(void);

void ts_gt1_update(float dt);
void ts_gt1_render(void);

void ts_gt2_update(float dt);
void ts_gt2_render(void);

void ts_cpu_update(float dt);
void ts_cpu_render(void);

void ts_set_cam_offset(float ox, float oy);
#endif
