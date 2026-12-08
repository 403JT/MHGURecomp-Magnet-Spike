#pragma once
#include "tf_skills.h"
typedef struct { float x,z; } TfEvadeDrive;
/* Direct helpers sample the current frame; blending skips fa00/fb20 only. */
TfEvadeDrive tf_evade_drive(unsigned action,unsigned motion,float frame,float source_speed,unsigned blending,unsigned enabled);
float tf_evade_iframes(unsigned base_ticks,unsigned scaled,const TfSkills *);
float tf_evade_cost(const TfSkills *);
float tf_dash_cost(const TfSkills *,unsigned grace);
unsigned tf_evade_ex_action(unsigned);
unsigned tf_evade_fill_action(unsigned group,unsigned action);
