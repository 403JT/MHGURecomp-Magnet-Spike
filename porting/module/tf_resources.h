/* W2 native loading boundary. No action/animation policy lives here. */
#pragma once
#include <stdint.h>
int tf_file_id_c(uint32_t *,uint32_t original_r10,const uint32_t *original_sp);
int tf_model_file_c(uint32_t *);
/* L2-F1M: raw final readiness guard; no owner allocation or teardown. */
int tf_model_reject_unready_c(uint32_t *);
int tf_pwl_metadata_c(uint32_t *,unsigned field);
int wp_tf_request_c(uint32_t *,const uint32_t *original_sp);
int wp_tf_arc_path_c(uint32_t *,const uint32_t *original_sp);
int wp_tf_weapon_motion_c(uint32_t *);
int wp_tf_art_motion_c(uint32_t *);
int wp_tf_pwl_file_c(uint32_t *);
int wp_tf_part_type_c(uint32_t *,uint32_t original_r6);
/* W3/W6 may apply a source-matched pose explicitly. Never remap a half from
 * model identity; part must match its actual cHunter weapon object pointer. */
struct tf_attach_pose { unsigned joint,state; float scale,pos[3],rot[4]; };
int tf_attach_pose(uint8_t *hunter,uint8_t *weapon,unsigned part,const struct tf_attach_pose *);
