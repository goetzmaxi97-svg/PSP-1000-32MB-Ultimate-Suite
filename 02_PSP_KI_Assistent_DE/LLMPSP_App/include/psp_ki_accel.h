#ifndef PSP_KI_ACCEL_H
#define PSP_KI_ACCEL_H

int   pspKiAccelInit(void);
int   pspKiAccelGetStatus(unsigned int *jobs_out);
float pspKiAccelMeDotF32(const float *a, const float *b, int n);

#endif
