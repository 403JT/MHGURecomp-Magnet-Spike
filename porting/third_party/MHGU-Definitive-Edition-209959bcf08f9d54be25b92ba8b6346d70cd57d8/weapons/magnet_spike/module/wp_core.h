/* Shared class-5 identity/state boundary. GPL-3.0-or-later. */
#pragma once
enum wp_kind { WP_NONE, WP_MS, WP_TONFA, WP_KIND_COUNT };
enum wp_namespace { WP_NS_NATIVE, WP_NS_MS, WP_NS_TONFA_PROTOTYPE, WP_NS_TONFA_FINAL, WP_NS_COUNT };
struct wp_identity { unsigned kind, local_id, ns; };
struct wp_descriptor { unsigned kind, host_class, populated; const char *name; };
struct wp_icon_spec {
    unsigned kind,id;
    uint16_t rect[2][3];
    const uint8_t *bitmap[2];
    unsigned bitmap_size[2];
};
#ifdef WP_MULTI
extern const struct wp_icon_spec wp_icons[];
extern const unsigned wp_icon_count;
#endif
extern const struct wp_descriptor wp_kinds[WP_KIND_COUNT];
/* L1-A: stored identity is namespace-qualified; final content is not ready. */
#define WP_TONFA_FINAL_TYPE 25u
#define WP_TONFA_FINAL_FAMILIES 204u
struct wp_namespace_descriptor {
    unsigned ns, kind, stored_type, base_offset, declared_count, content_ready;
};
extern const struct wp_namespace_descriptor wp_namespaces[WP_NS_COUNT];
const struct wp_namespace_descriptor *wp_namespace(unsigned ns);
unsigned wp_custom_type(unsigned type);
unsigned wp_declared(struct wp_identity id);
unsigned wp_equipment_type(struct wp_identity id);
unsigned wp_is_tonfa(struct wp_identity id);
enum wp_equipment_row { WP_ROW_BASE, WP_ROW_LEVEL, WP_ROW_CREATE, WP_ROW_PROCESS, WP_ROW_COUNT };
/* A provider owns separate row-index domains, stable namespace-specific caches,
 * and an identity witness. A never supplies fabricated final rows. */
struct wp_equipment_provider {
    unsigned ns, count[WP_ROW_COUNT];
    uint8_t *(*get[WP_ROW_COUNT])(void *,unsigned);
    unsigned (*base_id)(const void *);
    uint32_t (*model_file)(void *,unsigned,unsigned,unsigned);
};
const struct wp_equipment_provider *tf_equipment_provider(unsigned ns);
int tf_equipment_final_row_c(uint32_t *r,unsigned row_kind);
int tf_equipment_final_model_file(uint32_t *r,struct wp_identity id);
int tf_equipment_base_identity(const void *p,struct wp_identity *id);
/* L1-A END */

struct wp_identity wp_resolve(unsigned type, unsigned id);
struct wp_identity wp_info(const uint8_t *info);
unsigned wp_base_id(struct wp_identity id);
unsigned wp_populated(struct wp_identity id);
/* L2-C1 BEGIN: linked only for the non-exposing offline catalog. */
#ifdef WP_TF_CATALOG
unsigned wp_schema(struct wp_identity id);
unsigned wp_listable(struct wp_identity id);
unsigned wp_equippable(struct wp_identity id);
#endif
/* L2-C1 END */
#ifdef WP_MULTI
struct wp_record;
struct ms_state;
void ms_release_kind(uint8_t *p,struct ms_state *s,int live);
void ms_shared_fx_drain(void);
void wp_init(uint32_t *ms, const uint32_t *gs);
int wp_factory(uint8_t *info, uint8_t *obj, unsigned factory_kind);
unsigned wp_hunter_kind(uint8_t *p);
unsigned wp_motion_is_ms(uint8_t *unit);
unsigned wp_info_kind(const uint8_t *info);
struct ms_state *wp_ms_find(uint8_t *p);
struct ms_state *wp_ms_of(uint8_t *p);
struct wp_identity wp_hunter_identity(uint8_t *p);
#define WP_MS_HUNTER(p) (wp_hunter_kind(p)==WP_MS)
#else
/* Historical harnesses use deliberately incomplete equipment fixtures. They
 * exercise the unchanged MS implementation; wp tests build with WP_MULTI. */
#define WP_MS_HUNTER(p) 1
#endif
