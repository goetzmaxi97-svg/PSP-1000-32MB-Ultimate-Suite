#ifndef SCENES_PORTROYAL_H
#define SCENES_PORTROYAL_H

void pr_scenes_init(void);
void pr_scenes_free(void);

void pr_demo_update(float dt);
void pr_demo_render(void);

void pr_gt1_update(float dt);
void pr_gt1_render(void);

void pr_gt2_update(float dt);
void pr_gt2_render(void);

void pr_set_cam_offset(float ox, float oy);
#endif
