#ifndef SCENES_FIRESTRIKE_H
#define SCENES_FIRESTRIKE_H

void fs_scenes_init(void);
void fs_scenes_free(void);

void fs_demo_update(float dt);
void fs_demo_render(void);

void fs_gt1_update(float dt);
void fs_gt1_render(void);

void fs_gt2_update(float dt);
void fs_gt2_render(void);

void fs_phys_update(float dt);
void fs_phys_render(void);

void fs_comb_update(float dt);
void fs_comb_render(void);

void fs_set_cam_offset(float ox, float oy);
#endif
