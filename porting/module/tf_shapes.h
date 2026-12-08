#pragma once
#include <stdint.h>
typedef struct { uint16_t kind,bone; uint32_t flags; float radius,a[3],b[3]; } TfSourceShape;
extern const TfSourceShape tf_source_shapes[];
extern const uint16_t tf_source_shape_sets[96][2];
typedef int (*TfShapePose)(uint8_t *hunter,unsigned source_kind,unsigned source_bone,uint32_t flags,float world[16],float *uniform_scale);
void tf_shapes_bind(TfShapePose);
int tf_shapes_ready(void);
/* Pose is a validated source-local to world matrix, column-major. */
int tf_shape_transform(const TfSourceShape *,const float world[16],float scale,float out[9]);
int tf_hits_world_c(uint32_t *,const uint8_t *record,float *out,unsigned index);
uint32_t tf_shapes_missing(void);
