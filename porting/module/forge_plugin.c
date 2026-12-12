/* Forge plugin build only (build_module.py --forge): the module as a Forge plugin (romfs nativeNX/plugins/), in place
 * of exefs/subsdk1. Forge (github.com/Fexty12573/forge, or MHGU Recomp's own) loads it wherever it has room and calls
 * forge_onLoad and forge_onInit. forge_onInit does what rtld and the IPS's jumps do for subsdk1:
 *  - main's address comes from Forge (forge_mem_getMainTextAddr), and every word linked as a main address gets it
 *    (relocate_main_refs, forge_codegen.py main_ref);
 *  - the hooks go through forge_hook_create(target, detour, &original), which writes `ldr pc, [pc, #-4]; .word
 *    detour` at target. At a function's entry original runs the function, and an earlier hook of another mod on it
 *    first: two mods that hook one function both run. Inside a function original is its two words, then target + 8;
 *  - the literals that address the module's tables are written into main (forge_lits). MHGU Recomp runs main compiled
 *    ahead of time and interprets a function once a Forge hook sits inside it: each literal's user, and each function
 *    a trampoline jumps back into, has such a hook (forge_anchors, forge_codegen.py).
 * The word patches stay in the IPS. Forge's types and calls: include/forge/hook.h, mem.h, plugin.cpp
 * (PluginInitParam) of Fexty12573/forge. Ported from MHGU Definitive Edition's module/forge_plugin.c
 * (github.com/cerroverb/MHGU-Definitive-Edition, commit c494ef7). */
#include <stdint.h>
#include "util.h"
#include "game.h"

typedef struct {
    void *target, *detour, *original, *context;
    void **ctx_cell;
    _Bool has_ctx;
} ForgeHook;
ForgeHook forge_hook_create(void *target, void *detour, void **original);
uint32_t forge_mem_getMainTextAddr(void);

typedef struct { uint16_t major, minor, patch; char name[64]; } PluginInitParam;

/* forge_codegen.py tables_asm (forge_tables.S) */
struct forge_hook { uint32_t site; void *tramp; uint32_t *ret; };            /* ret 0: no original wanted */
struct forge_lit { uint32_t lit, pc, target, old; };                        /* new literal = target - pc */
struct forge_anchor { uint32_t site; void *stub; uint32_t *orig; };
extern const struct forge_hook forge_hooks[];
extern const struct forge_lit forge_lits[];
extern const struct forge_anchor forge_anchors[];
extern const uint32_t forge_hooks_n, forge_lits_n, forge_anchors_n;

extern const uint32_t __rel_dyn_start[], __rel_dyn_end[];   /* forge_link.ld */
extern char __module_start[];

void module_init(void);

#define R_ARM_RELATIVE 23
#define CHECK_SITE 0x56ef50u   /* local.c module_init: the word it checks main by */
#define CHECK_WORD 0xe92d41f0u

/* Forge relocated every R_ARM_RELATIVE word against this module's base. The ones linked as base + FORGE_MAIN_MARK +
 * offset are main addresses: main + offset now. */
static void relocate_main_refs(uint32_t main)
{
    uint32_t base = (uint32_t)(uintptr_t)__module_start;
    for (const uint32_t *r = __rel_dyn_start; r < __rel_dyn_end; r += 2) {
        if ((r[1] & 0xff) != R_ARM_RELATIVE) continue;
        uint32_t *w = (uint32_t *)(uintptr_t)(base + r[0]), off = *w - base - FORGE_MAIN_MARK;
        if (off < FORGE_MAIN_END) *w = main + off;
    }
}

__attribute__((visibility("default"))) void forge_onLoad(PluginInitParam *p)
{
    p->major = 1, p->minor = 0, p->patch = 0;   /* any Forge 1.x or later: only hooks are used */
    const char *n = "Magnet Spike + Tonfa";
    for (int i = 0; n[i]; i++) p->name[i] = n[i];
}

static int hook(uint32_t site, void *detour, uint32_t *orig)
{
    ForgeHook h = forge_hook_create((void *)(uintptr_t)site, detour, (void **)orig);
    return h.target && (!orig || *orig);
}

__attribute__((visibility("default"))) void forge_onInit(void)
{
    uint32_t main = forge_mem_getMainTextAddr();
    g_main_base = main;
    relocate_main_refs(main);
    uint32_t w = *(volatile uint32_t *)MAIN(CHECK_SITE);
    if (w != CHECK_WORD) {
        logf("ms-local: main at %x holds %x at +%x, expected %x: not MHGU 1.4.0, nothing installed", main, w,
             CHECK_SITE, CHECK_WORD);
        return;
    }
    module_init();
    int lits = 0, anchors = 0, hooks = 0;
    for (uint32_t i = 0; i < forge_lits_n; i++) {        /* before the anchors: Forge's originals copy words */
        volatile uint32_t *p = (volatile uint32_t *)(uintptr_t)forge_lits[i].lit;
        if (*p == forge_lits[i].old) *p = forge_lits[i].target - forge_lits[i].pc, lits++;
        else logf("ms-local: literal main+%x holds %x, expected %x: not patched", forge_lits[i].lit - main, *p, forge_lits[i].old);
    }
    for (uint32_t i = 0; i < forge_anchors_n; i++) {
        if (hook(forge_anchors[i].site, forge_anchors[i].stub, forge_anchors[i].orig)) anchors++;
        else logf("ms-local: anchor hook at main+%x failed", forge_anchors[i].site - main);
    }
    for (uint32_t i = 0; i < forge_hooks_n; i++) {
        if (hook(forge_hooks[i].site, forge_hooks[i].tramp, forge_hooks[i].ret)) hooks++;
        else logf("ms-local: hook at main+%x failed", forge_hooks[i].site - main);
    }
    logf("ms-local: Forge plugin: %d of %u hooks, %d of %u literals, %d of %u anchor hooks", hooks, forge_hooks_n, lits,
         forge_lits_n, anchors, forge_anchors_n);
}
