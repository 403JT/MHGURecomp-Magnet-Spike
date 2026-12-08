#pragma once
#include <stdint.h>
typedef int (*TfSkillQuery)(void *,unsigned effect);
typedef struct { int8_t focus,evasion,constitution,runner,sharpness; uint8_t guard,airborne,artillery,extender,mindseye; } TfSkills;
/* S: bubbly and food tiers are explicit validated state, never guessed. */
void tf_skills_read(TfSkills *,TfSkillQuery,void *,unsigned bubbly,unsigned food_constitution);
float tf_skill_charge(const TfSkills *);
float tf_skill_stamina(const TfSkills *);
float tf_skill_dash(const TfSkills *);
int tf_skill_iframe_ticks(const TfSkills *);
unsigned tf_skill_bounce_ticks(const TfSkills *,unsigned air_ex);
int tf_skill_sharpness(const TfSkills *,unsigned cost,unsigned random_bit);
int tf_skill_gp(const TfSkills *,unsigned param,unsigned previous);
/* C:10a5f900 gate. Inputs are source effects1c9 /20b,101c5b20 and
 *10a8c450(1); the approved GU Extender maps to1c9, base SR level0. */
unsigned tf_source_extender(unsigned skill_1c9,unsigned skill_20b,unsigned drawing_eligible,unsigned weapon_level);
int tf_skills_native(void *hunter,TfSkills *);
