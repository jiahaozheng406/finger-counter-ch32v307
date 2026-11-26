#ifndef FINGER_COUNT_H
#define FINGER_COUNT_H
#include <stdint.h>
typedef struct {int count;unsigned area,cx,cy,radius;uint8_t tips[5][2];} FingerCount;
/* Consumes RGB64. The pixel buffer becomes scratch memory after segmentation. */
void finger_count(uint8_t *rgb,FingerCount *result);
#endif
