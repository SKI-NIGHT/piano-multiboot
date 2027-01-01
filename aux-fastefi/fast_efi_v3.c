#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    void *prev;
    void *next;
} klist;

typedef struct {
    void *domain;
    void *extra;
    void *memory;
    size_t pages;
    size_t *free_pages;
} efi_arena_view;

typedef struct {
    uint32_t source;
    uint32_t type;
    uint32_t prot;
    uint32_t pad;
    size_t first;
    size_t length;
} efi_page_record;

typedef struct {
    uint32_t type;
    uint32_t pad;
    uint64_t physical_start;
    uint64_t virtual_start;
    uint64_t pages;
    uint64_t attribute;
} efi_memory_descriptor;

typedef int (*efi_memory_map_emit)(const efi_memory_descriptor *desc, size_t index, void *data);

#define MAX_ARENAS             64U

typedef struct {
    void *domain;
    uint64_t kexec_gen;
    uint64_t region_sig;
    uint64_t other_sig;
    size_t prev_cnt;
    uint64_t prev_bases[MAX_ARENAS];
} fast_map_state;

typedef struct {
    uint64_t last_refresh_tick;
    void *last_refresh_domain;
    void *nanosic_client;
    const void *nanosic_id;
    uint32_t nanosic_busy;
    uint32_t nanosic_active;
} v3_ctrl_state;

typedef struct {
    uint64_t base;
    uint64_t end;
    efi_arena_view view;
} arena_span;

#define EFI_SUCCESS            0ULL
#define EFI_INVALID_PARAMETER  0x8000000000000002ULL
#define EFI_ABORTED            0x8000000000000015ULL
#define EPROBE_DEFER           517

/* Domain field offsets verified from k_raw.bin */
#define DOM_STATE(d)           (*(volatile uint32_t *)((uint8_t *)(d) + 56))
#define DOM_LOCK(d)            ((void *)((uint8_t *)(d) + 128))
#define DOM_ARENAS(d)          (*(klist **)((uint8_t *)(d) + 1800))
#define DOM_ARENA_GEN(d)       (*(uint64_t *)((uint8_t *)(d) + 1808))
#define DOM_REGIONS(d)         (*(klist **)((uint8_t *)(d) + 1816))
#define DOM_MEM_GEN(d)         (*(uint64_t *)((uint8_t *)(d) + 1864))
#define DOM_MAP_CACHE(d)       (*(efi_memory_descriptor **)((uint8_t *)(d) + 1936))
#define DOM_MAP_CACHE_CNT(d)   (*(size_t *)((uint8_t *)(d) + 1944))
#define DOM_MAP_CACHE_KEY(d)   (*(uint64_t *)((uint8_t *)(d) + 1952))
#define DOM_MAP_CACHE_IVER(d)  (*(uint64_t *)((uint8_t *)(d) + 1960))

#define REG_MEM(r)             (*(void **)((uint8_t *)(r) + 16))
#define REG_TYPE(r)            (*(uint32_t *)((uint8_t *)(r) + 24))
#define REG_PROT(r)            (*(uint32_t *)((uint8_t *)(r) + 28))

extern void mutex_lock_uninterruptible(void *m);
extern void mutex_unlock(void *m);
extern void *malloc(size_t n);
extern void free(void *p);
extern klist *list_first(klist *l);
extern uint64_t mm_pinned_phys(void *mem);
extern size_t mm_pinned_size(void *mem);
extern void efi_arena_primary(void *domain, efi_arena_view *view);
extern void efi_arena_extra(void *domain, void *arena, efi_arena_view *view);
extern efi_page_record *efi_arena_record(const efi_arena_view *view, size_t idx);
extern uint64_t efi_inventory_generation(void);
extern uint64_t kexec_reserved_generation(void);
extern uint64_t orig_walk_memory_map_part0(void *domain, efi_memory_map_emit emit, void *data, size_t *count, uint64_t *key);
extern uint64_t orig_efi_domain_allocate_pages(void *domain, uint32_t alloc, uint32_t type, size_t pages, uint64_t *addr);
extern int orig_efi_providers_refresh(void *domain);
extern uint64_t orig_efi_service_boot_exit(void *a, void *b, void *c);
extern void *task_create_kernel(const char *name, int (*entry)(void *), void *arg);
extern int task_start(void *task);
extern void task_msleep(uint64_t ms);
extern int orig_nanosic_probe_tramp(void *client, const void *id);

extern uint8_t efi_map_snapshot_lock[];
extern klist *inventory_domains;
extern fast_map_state fast_state;
extern v3_ctrl_state v3_ctrl;

/* O(N) replacement for choose_free (fixes O(N * pages) allocate_max_address stall) */
size_t fast_choose_free(const efi_arena_view *view, uint32_t allocation, size_t pages, uint64_t limit) {
    if (pages > view->pages || pages > *view->free_pages)
        return (size_t)-1;
    uint64_t base = mm_pinned_phys(view->memory);
    if (allocation == 1U /* allocate_max_address */) {
        if (limit < base + 4095ULL)
            return (size_t)-1;
        uint64_t diff = limit - base;
        uint64_t avail = (diff == ~0ULL) ? (~0ULL >> 12) : ((diff + 1ULL) >> 12);
        if (avail < pages)
            return (size_t)-1;
        size_t end = (avail < view->pages) ? (size_t)avail : view->pages;
        size_t run = 0;
        for (size_t i = end; i > 0; ) {
            i--;
            if (efi_arena_record(view, i)->source != 0U) {
                run = 0;
            } else if (++run == pages) {
                return i;
            }
        }
        return (size_t)-1;
    } else {
        size_t run = 0;
        for (size_t i = 0; i < view->pages; i++) {
            if (efi_arena_record(view, i)->source != 0U) {
                run = 0;
            } else if (++run == pages) {
                return i + 1U - pages;
            }
        }
        return (size_t)-1;
    }
}

static uint64_t compute_region_sig(void *domain) {
    uint64_t h = 0x9e3779b97f4a7c15ULL;
    for (klist *n = list_first(DOM_REGIONS(domain)); n; n = (klist *)n->next) {
        uint64_t p = mm_pinned_phys(REG_MEM(n));
        uint64_t s = (uint64_t)mm_pinned_size(REG_MEM(n));
        uint64_t tp = ((uint64_t)REG_TYPE(n) << 32) | (uint64_t)REG_PROT(n);
        h = (h * 1315423911ULL) ^ p ^ (s << 7) ^ tp;
    }
    return h;
}

/* Hash all other domains in inventory_domains so multi-domain boot (Runtime 1 + Runtime 2)
 * uses the fast path whenever other domains are idle, and falls back if any other domain changes. */
static uint64_t compute_other_sig(void *self) {
    uint64_t h = 0x517cc1b727220a95ULL;
    for (klist *l = list_first(inventory_domains); l; l = (klist *)l->next) {
        void *d = (uint8_t *)l - 16; /* offsetof(efi_domain, inventory) == 16 */
        if (d == self)
            continue;
        h = (h * 1315423911ULL) ^ (uintptr_t)d ^ DOM_MEM_GEN(d) ^ (DOM_ARENA_GEN(d) << 17) ^
            ((uint64_t)DOM_STATE(d) << 40);
    }
    return h;
}

/* Verify every previously cached arena base is still present in current sorted spans[] */
static bool prev_bases_subset(const uint64_t *prev, size_t nprev, const arena_span *spans, size_t nspans) {
    size_t j = 0;
    for (size_t i = 0; i < nprev; i++) {
        while (j < nspans && spans[j].base < prev[i])
            j++;
        if (j >= nspans || spans[j].base != prev[i])
            return false;
    }
    return true;
}

static size_t collect_sorted_spans(void *domain, arena_span *spans) {
    size_t nspans = 0;
    efi_arena_view pview;
    efi_arena_primary(domain, &pview);
    if (pview.pages > (~0ULL >> 12)) return MAX_ARENAS + 1U;
    uint64_t pbase = mm_pinned_phys(pview.memory);
    uint64_t pend = pbase + ((uint64_t)pview.pages << 12);
    if (pend < pbase) return MAX_ARENAS + 1U;
    bool pinserted = false;

    for (klist *n = list_first(DOM_ARENAS(domain)); n; n = (klist *)n->next) {
        efi_arena_view eview;
        efi_arena_extra(domain, n, &eview);
        if (eview.pages > (~0ULL >> 12)) return MAX_ARENAS + 1U;
        uint64_t ebase = mm_pinned_phys(eview.memory);
        uint64_t eend = ebase + ((uint64_t)eview.pages << 12);
        if (eend < ebase) return MAX_ARENAS + 1U;
        if (!pinserted && pbase < ebase) {
            if (nspans >= MAX_ARENAS) return MAX_ARENAS + 1U;
            if (nspans > 0 && spans[nspans - 1].end > pbase) return MAX_ARENAS + 1U;
            spans[nspans++] = (arena_span){ .base = pbase, .end = pend, .view = pview };
            pinserted = true;
        }
        if (nspans >= MAX_ARENAS) return MAX_ARENAS + 1U;
        if (nspans > 0 && spans[nspans - 1].end > ebase) return MAX_ARENAS + 1U;
        spans[nspans++] = (arena_span){ .base = ebase, .end = eend, .view = eview };
    }
    if (!pinserted) {
        if (nspans >= MAX_ARENAS) return MAX_ARENAS + 1U;
        if (nspans > 0 && spans[nspans - 1].end > pbase) return MAX_ARENAS + 1U;
        spans[nspans++] = (arena_span){ .base = pbase, .end = pend, .view = pview };
    }
    return nspans;
}

static bool push_merged(efi_memory_descriptor *out, size_t *cnt, size_t cap,
                        uint32_t type, uint64_t start, uint64_t pages, uint64_t attr) {
    if (!pages)
        return true;
    if (*cnt > 0) {
        efi_memory_descriptor *prev = &out[*cnt - 1];
        if (prev->type == type && prev->attribute == attr &&
            prev->physical_start + (prev->pages << 12) == start) {
            prev->pages += pages;
            return true;
        }
    }
    if (*cnt >= cap)
        return false;
    efi_memory_descriptor *d = &out[(*cnt)++];
    d->type = type;
    d->pad = 0;
    d->physical_start = start;
    d->virtual_start = 0;
    d->pages = pages;
    d->attribute = attr;
    return true;
}

size_t fast_merge_map(const efi_memory_descriptor *old_map, size_t old_cnt,
                      const arena_span *spans, size_t nspans,
                      const efi_memory_descriptor *fresh, size_t fresh_cnt,
                      efi_memory_descriptor *out, size_t out_cap) {
    size_t out_cnt = 0;
    size_t s = 0, f = 0;

    for (size_t i = 0; i < old_cnt; i++) {
        uint64_t cur = old_map[i].physical_start;
        uint64_t dend = cur + (old_map[i].pages << 12);
        uint32_t dtype = old_map[i].type;
        uint64_t dattr = old_map[i].attribute;

        while (cur < dend) {
            while (s < nspans && spans[s].end <= cur) {
                while (f < fresh_cnt && fresh[f].physical_start < spans[s].end) {
                    if (!push_merged(out, &out_cnt, out_cap, fresh[f].type,
                                     fresh[f].physical_start, fresh[f].pages, fresh[f].attribute))
                        return (size_t)-1;
                    f++;
                }
                s++;
            }
            if (s >= nspans || spans[s].base >= dend) {
                if (!push_merged(out, &out_cnt, out_cap, dtype, cur, (dend - cur) >> 12, dattr))
                    return (size_t)-1;
                cur = dend;
            } else {
                if (cur < spans[s].base) {
                    if (!push_merged(out, &out_cnt, out_cap, dtype, cur, (spans[s].base - cur) >> 12, dattr))
                        return (size_t)-1;
                    cur = spans[s].base;
                }
                while (f < fresh_cnt && fresh[f].physical_start < spans[s].end) {
                    if (!push_merged(out, &out_cnt, out_cap, fresh[f].type,
                                     fresh[f].physical_start, fresh[f].pages, fresh[f].attribute))
                        return (size_t)-1;
                    f++;
                }
                if (dend <= spans[s].end) {
                    cur = dend;
                } else {
                    cur = spans[s].end;
                    s++;
                }
            }
        }
    }
    while (f < fresh_cnt) {
        if (!push_merged(out, &out_cnt, out_cap, fresh[f].type,
                         fresh[f].physical_start, fresh[f].pages, fresh[f].attribute))
            return (size_t)-1;
        f++;
    }
    return out_cnt;
}

/* Exact match to inventory.c:overlay() + physical-map.c:owned_page():
 * EFI_ALLOCATION_IMAGE (source==4) MUST use conservative efi_allocation_prot(type)
 * rather than per-section record->prot (prevents leaking EFI_MEMORY_RO/XP on bootmgfw.efi
 * which caused BlInitializeLibrary failed 0xc00000bb in fast-EFI v3). */
static void page_desc_exact(const efi_page_record *rec, uint32_t *type, uint64_t *attr) {
    *attr = 0x8ULL; /* EFI_MEMORY_WB */
    if (rec->source == 0U /* EFI_ALLOCATION_FREE */) {
        *type = 7U; /* efi_conventional_memory */
        return;
    }
    *type = rec->type;
    uint32_t prot = (rec->source == 4U /* EFI_ALLOCATION_IMAGE */)
        ? ((rec->type == 6U /* efi_rs_data */) ? 3U : 7U)
        : rec->prot;
    if (!(prot & 4U /* VM_EXEC */))  *attr |= 0x4000ULL;           /* EFI_MEMORY_XP */
    if (!(prot & 2U /* VM_WRITE */)) *attr |= 0x20000ULL;          /* EFI_MEMORY_RO */
    if (!(prot & 1U /* VM_READ */))  *attr |= 0x2000ULL;           /* EFI_MEMORY_RP */
    if (*type == 5U || *type == 6U)  *attr |= 0x8000000000000000ULL; /* EFI_MEMORY_RUNTIME */
}

static void fast_snapshot_arena(const efi_arena_view *view, efi_memory_descriptor *out, size_t cap, size_t *cnt) {
    uint64_t base = mm_pinned_phys(view->memory);
    for (size_t first = 0; first < view->pages; ) {
        uint32_t t, nt;
        uint64_t a, na;
        page_desc_exact(efi_arena_record(view, first), &t, &a);
        size_t end = first + 1U;
        while (end < view->pages) {
            page_desc_exact(efi_arena_record(view, end), &nt, &na);
            if (nt != t || na != a)
                break;
            end++;
        }
        if (out && *cnt < cap) {
            efi_memory_descriptor *d = &out[*cnt];
            d->type = t;
            d->pad = 0;
            d->physical_start = base + (first << 12);
            d->virtual_start = 0;
            d->pages = end - first;
            d->attribute = a;
        }
        (*cnt)++;
        first = end;
    }
}

uint64_t fast_walk_memory_map(void *domain, efi_memory_map_emit emit, void *data, size_t *count, uint64_t *key) {
    if (!domain || !count || !key)
        return EFI_INVALID_PARAMETER;

    mutex_lock_uninterruptible(efi_map_snapshot_lock);
    mutex_lock_uninterruptible(DOM_LOCK(domain));

    if (DOM_STATE(domain) != 0U) {
        mutex_unlock(DOM_LOCK(domain));
        mutex_unlock(efi_map_snapshot_lock);
        return EFI_ABORTED;
    }

    uint64_t kg = kexec_reserved_generation();
    uint64_t rsig = compute_region_sig(domain);
    uint64_t osig = compute_other_sig(domain);
    uint64_t stable = efi_inventory_generation() ^ (kg << 48);

    efi_memory_descriptor *old_map = DOM_MAP_CACHE(domain);
    size_t old_cnt = DOM_MAP_CACHE_CNT(domain);
    void *cached_dom = __atomic_load_n(&fast_state.domain, __ATOMIC_ACQUIRE);

    if (cached_dom == NULL) {
        /* Invalidated by a failed AllocatePages (e.g. AllocateAddress hit host-claimed RAM):
         * force orig_walk_memory_map_part0 to perform a fresh live host RAM scan. */
        DOM_MAP_CACHE_KEY(domain) = 0ULL;
        DOM_MAP_CACHE_IVER(domain) = 0ULL;
    }

    if (old_map && old_cnt > 0 &&
        cached_dom == domain &&
        fast_state.kexec_gen == kg &&
        fast_state.region_sig == rsig &&
        fast_state.other_sig == osig) {

        if (DOM_MAP_CACHE_KEY(domain) == stable) {
            mutex_unlock(DOM_LOCK(domain));
            for (size_t i = 0; emit && i < old_cnt; i++) {
                if (emit(&old_map[i], i, data)) {
                    mutex_unlock(efi_map_snapshot_lock);
                    return EFI_INVALID_PARAMETER;
                }
            }
            *count = old_cnt;
            *key = stable;
            mutex_unlock(efi_map_snapshot_lock);
            return EFI_SUCCESS;
        }

        arena_span spans[MAX_ARENAS];
        size_t nspans = collect_sorted_spans(domain, spans);
        if (nspans <= MAX_ARENAS &&
            prev_bases_subset(fast_state.prev_bases, fast_state.prev_cnt, spans, nspans)) {
            size_t fresh_cnt = 0;
            for (size_t a = 0; a < nspans; a++)
                fast_snapshot_arena(&spans[a].view, NULL, 0, &fresh_cnt);

            size_t out_cap = old_cnt + fresh_cnt + nspans * 2U + 8U;
            efi_memory_descriptor *fresh = fresh_cnt ? (efi_memory_descriptor *)malloc(fresh_cnt * sizeof(*fresh)) : NULL;
            efi_memory_descriptor *out = (efi_memory_descriptor *)malloc(out_cap * sizeof(*out));
            if ((!fresh_cnt || fresh) && out) {
                size_t filled = 0;
                for (size_t a = 0; a < nspans; a++)
                    fast_snapshot_arena(&spans[a].view, fresh, fresh_cnt, &filled);

                size_t out_cnt = fast_merge_map(old_map, old_cnt, spans, nspans, fresh, filled, out, out_cap);
                if (fresh) free(fresh);
                if (out_cnt != (size_t)-1) {
                    free(old_map);
                    DOM_MAP_CACHE(domain) = out;
                    DOM_MAP_CACHE_CNT(domain) = out_cnt;
                    DOM_MAP_CACHE_KEY(domain) = stable;
                    DOM_MAP_CACHE_IVER(domain) = 0ULL;
                    fast_state.prev_cnt = nspans;
                    for (size_t a = 0; a < nspans; a++)
                        fast_state.prev_bases[a] = spans[a].base;
                    mutex_unlock(DOM_LOCK(domain));

                    for (size_t i = 0; emit && i < out_cnt; i++) {
                        if (emit(&out[i], i, data)) {
                            mutex_unlock(efi_map_snapshot_lock);
                            return EFI_INVALID_PARAMETER;
                        }
                    }
                    *count = out_cnt;
                    *key = stable;
                    mutex_unlock(efi_map_snapshot_lock);
                    return EFI_SUCCESS;
                }
                fresh = NULL;
            }
            if (fresh) free(fresh);
            if (out) free(out);
        }
    }

    /* Full scan fallback (first call, arena shrunk, region/kexec/other-domain changed) */
    mutex_unlock(DOM_LOCK(domain));
    mutex_unlock(efi_map_snapshot_lock);

    uint64_t status = orig_walk_memory_map_part0(domain, emit, data, count, key);
    if (status == EFI_SUCCESS) {
        mutex_lock_uninterruptible(efi_map_snapshot_lock);
        mutex_lock_uninterruptible(DOM_LOCK(domain));
        if (DOM_STATE(domain) == 0U && DOM_MAP_CACHE(domain) != NULL) {
            arena_span spans[MAX_ARENAS];
            size_t nspans = collect_sorted_spans(domain, spans);
            if (nspans <= MAX_ARENAS) {
                fast_state.kexec_gen = kexec_reserved_generation();
                fast_state.region_sig = compute_region_sig(domain);
                fast_state.other_sig = compute_other_sig(domain);
                fast_state.prev_cnt = nspans;
                for (size_t a = 0; a < nspans; a++)
                    fast_state.prev_bases[a] = spans[a].base;
                __atomic_store_n(&fast_state.domain, domain, __ATOMIC_RELEASE);
            } else {
                __atomic_store_n(&fast_state.domain, (void *)0, __ATOMIC_RELEASE);
            }
        }
        mutex_unlock(DOM_LOCK(domain));
        mutex_unlock(efi_map_snapshot_lock);
    }
    return status;
}

/* === Fix #1B-guard: Invalidate fast host-RAM map cache on failed AllocatePages ===
 * If host kernel threads claim a page that our cached map still listed as
 * EfiConventionalMemory, AllocatePages(AllocateAddress) returns EFI_NOT_FOUND
 * and bootmgfw.efi retries GetMemoryMap(). Clearing fast_state.domain ensures
 * the very next GetMemoryMap() rescans live host RAM instead of looping forever. */
#ifndef HOST_TEST
__attribute__((section(".blk_d")))
#endif
uint64_t fast_alloc_pages_guard(void *domain, uint32_t alloc, uint32_t type, size_t pages, uint64_t *addr) {
    uint64_t st = orig_efi_domain_allocate_pages(domain, alloc, type, pages, addr);
    if (st != EFI_SUCCESS)
        __atomic_store_n(&fast_state.domain, (void *)0, __ATOMIC_RELEASE);
    return st;
}

#ifndef HOST_TEST
/* === Fix #1A: Rate-limit efi_providers_refresh to once per 250 ms === */
__attribute__((section(".blk_c")))
int fast_providers_refresh(void *domain) {
    uint64_t now;
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(now));
    uint64_t prev = v3_ctrl.last_refresh_tick;
    if (v3_ctrl.last_refresh_domain == domain && prev != 0ULL && (now - prev) < 4800000ULL /* 250 ms */)
        return 0;
    v3_ctrl.last_refresh_domain = domain;
    v3_ctrl.last_refresh_tick = now;
    return orig_efi_providers_refresh(domain);
}

/* === Fix #2A: Async nanosic_probe + ExitBootServices completion guard === */
__attribute__((section(".blk_c")))
static int nanosic_bg_worker(void *arg) {
    (void)arg;
    for (int tries = 0; tries < 20; tries++) {
        int r = orig_nanosic_probe_tramp(v3_ctrl.nanosic_client, v3_ctrl.nanosic_id);
        if (r != EPROBE_DEFER)
            break;
        task_msleep(50);
    }
    __atomic_store_n(&v3_ctrl.nanosic_busy, 0U, __ATOMIC_RELEASE);
    __atomic_sub_fetch(&v3_ctrl.nanosic_active, 1U, __ATOMIC_ACQ_REL);
    return 0;
}

__attribute__((section(".blk_c")))
int async_nanosic_probe(void *client, const void *id) {
    /* Track every active probe (background or synchronous fallback) so ExitBootServices
     * never proceeds while any nanosic_probe invocation is still running. */
    __atomic_add_fetch(&v3_ctrl.nanosic_active, 1U, __ATOMIC_ACQ_REL);
    if (__atomic_exchange_n(&v3_ctrl.nanosic_busy, 1U, __ATOMIC_ACQ_REL) != 0U) {
        int r = orig_nanosic_probe_tramp(client, id);
        __atomic_sub_fetch(&v3_ctrl.nanosic_active, 1U, __ATOMIC_ACQ_REL);
        return r;
    }
    v3_ctrl.nanosic_client = client;
    v3_ctrl.nanosic_id = id;
    void *t = task_create_kernel("nanosic-bg", nanosic_bg_worker, NULL);
    if (t && task_start(t) == 0)
        return 0;
    /* Fallback to synchronous probe if thread spawn failed */
    int r = orig_nanosic_probe_tramp(client, id);
    __atomic_store_n(&v3_ctrl.nanosic_busy, 0U, __ATOMIC_RELEASE);
    __atomic_sub_fetch(&v3_ctrl.nanosic_active, 1U, __ATOMIC_ACQ_REL);
    return r;
}

__attribute__((section(".blk_c")))
uint64_t fast_boot_exit_guard(void *a, void *b, void *c) {
    while (__atomic_load_n(&v3_ctrl.nanosic_active, __ATOMIC_ACQUIRE) != 0U ||
           __atomic_load_n(&v3_ctrl.nanosic_busy, __ATOMIC_ACQUIRE) != 0U)
        task_msleep(10);
    return orig_efi_service_boot_exit(a, b, c);
}
#endif
