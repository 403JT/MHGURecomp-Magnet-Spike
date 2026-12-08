/* L2-F1M immutable model routing; no owner state or production exposure. */
#pragma once
#include <stdint.h>
unsigned tf_catalog_model_enabled(unsigned family);
unsigned tf_catalog_model_appearance(unsigned family);
uint32_t tf_catalog_model_id(unsigned family,unsigned native_part);
const char *tf_catalog_model_path(unsigned family,unsigned appearance);
/* 0=native/prototype/MS; 1=ready enabled final; -1=unsafe final. */
int tf_catalog_model_owner(const void *hunter,unsigned *family);
