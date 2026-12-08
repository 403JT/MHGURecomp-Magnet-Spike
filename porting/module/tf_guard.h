#pragma once
#include <stdint.h>
#include "tf_skills.h"
/* Pure source response, AFTER authenticated incoming classification. Native
 * flags20 and source chip80 are intentionally distinct typed inputs. */
typedef struct { unsigned gp,power,micro,chip_through,damage; int guard_delta; } TfGuardInput;
typedef struct { unsigned recoil,sharpness,chip; float stamina; } TfGuardResult;
unsigned tf_guard_angle(uint16_t facing,uint16_t incoming);
TfGuardResult tf_guard_response(const TfGuardInput *,const TfSkills *);
/* Authenticated SOURCE profile: bit0 selector20, bit1 inside source cone.
 * No GU skill/attack bit is implicitly an enhanced-guard carrier. */
TfGuardResult tf_guard_response_profile(const TfGuardInput *,const TfSkills *,unsigned);
