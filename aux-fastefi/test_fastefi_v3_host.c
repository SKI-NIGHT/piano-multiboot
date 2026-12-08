#define HOST_TEST 1
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fast_efi_v3.c"

/* Host mocks */
uint8_t efi_map_snapshot_lock[64];
klist *inventory_domains = NULL;
fast_map_state fast_state;
v3_ctrl_state v3_ctrl;

void mutex_lock_uninterruptible(void *m) { (void)m; }
void mutex_unlock(void *m) { (void)m; }
klist *list_first(klist *l) {
    if (!l) return NULL;
    while (l->prev) l = (klist *)l->prev;
    return l;
}

typedef struct {
    uint64_t phys;
    size_t size;
} mock_mem;

typedef struct {
    klist node;
    mock_mem *mem;
    size_t pages;
    size_t free_pages;
    efi_page_record *records;
} mock_extra_arena;

typedef struct {
    uint8_t raw[2048];
    mock_mem primary_mem;
    size_t primary_pages;
    size_t primary_free;
    efi_page_record *primary_records;
} mock_domain;

static uint64_t g_inv_gen = 1;
static uint64_t g_kexec_gen = 1;
static int g_full_scans = 0;
static uint64_t g_alloc_ret = EFI_SUCCESS;

uint64_t orig_efi_domain_allocate_pages(void *domain, uint32_t alloc, uint32_t type, size_t pages, uint64_t *addr) {
    (void)domain; (void)alloc; (void)type; (void)pages; (void)addr;
    return g_alloc_ret;
}

uint64_t mm_pinned_phys(void *mem) { return ((mock_mem *)mem)->phys; }
size_t mm_pinned_size(void *mem) { return ((mock_mem *)mem)->size; }
uint64_t efi_inventory_generation(void) { return g_inv_gen; }
uint64_t kexec_reserved_generation(void) { return g_kexec_gen; }

void efi_arena_primary(void *domain, efi_arena_view *view) {
    mock_domain *d = (mock_domain *)domain;
    view->domain = domain;
    view->extra = NULL;
    view->memory = &d->primary_mem;
    view->pages = d->primary_pages;
    view->free_pages = &d->primary_free;
}

void efi_arena_extra(void *domain, void *arena, efi_arena_view *view) {
    mock_extra_arena *a = (mock_extra_arena *)arena;
    view->domain = domain;
    view->extra = arena;
    view->memory = a->mem;
    view->pages = a->pages;
    view->free_pages = &a->free_pages;
}

efi_page_record *efi_arena_record(const efi_arena_view *view, size_t idx) {
    if (view->extra) return &((mock_extra_arena *)view->extra)->records[idx];
    return &((mock_domain *)view->domain)->primary_records[idx];
}

/* Ground-truth full map over [0x80000000, 0x80400000) with 1024 pages */
#define TOTAL_PAGES 1024
#define RAM_BASE    0x80000000ULL

static void truth_page_desc(const efi_page_record *r, uint32_t *t, uint64_t *attr) {
    *attr = 8ULL; /* EFI_MEMORY_WB */
    if (r->source == 0U) {
        *t = 7U;
        return;
    }
    *t = r->type;
    /* Exact inventory.c:76 + physical-map.c:140 semantics */
    uint32_t prot = (r->source == 4U) ? ((r->type == 6U) ? 3U : 7U) : r->prot;
    if (!(prot & 4U)) *attr |= 0x4000ULL;           /* EFI_MEMORY_XP */
    if (!(prot & 2U)) *attr |= 0x20000ULL;          /* EFI_MEMORY_RO */
    if (!(prot & 1U)) *attr |= 0x2000ULL;           /* EFI_MEMORY_RP */
    if (*t == 5U || *t == 6U) *attr |= 0x8000000000000000ULL;
}

static void build_truth_map(mock_domain *d, efi_memory_descriptor *out, size_t *out_cnt) {
    uint32_t pt[TOTAL_PAGES];
    uint64_t pa[TOTAL_PAGES];
    for (size_t i = 0; i < TOTAL_PAGES; i++) {
        pt[i] = 7U; pa[i] = 8ULL; /* Conventional */
    }
    /* Reserved hole at pages 400..420 */
    for (size_t i = 400; i < 420; i++) { pt[i] = 0U; pa[i] = 8ULL; }
    /* Runtime 1 fixed reserved range at pages 800..816 */
    for (size_t i = 800; i < 816; i++) { pt[i] = 6U; pa[i] = 8ULL | (1ULL << 63); }

    arena_span spans[MAX_ARENAS];
    size_t n = collect_sorted_spans(d, spans);
    for (size_t s = 0; s < n; s++) {
        size_t base_p = (spans[s].base - RAM_BASE) >> 12;
        for (size_t k = 0; k < spans[s].view.pages; k++) {
            efi_page_record *r = efi_arena_record(&spans[s].view, k);
            truth_page_desc(r, &pt[base_p + k], &pa[base_p + k]);
        }
    }
    *out_cnt = 0;
    for (size_t i = 0; i < TOTAL_PAGES; ) {
        size_t j = i + 1;
        while (j < TOTAL_PAGES && pt[j] == pt[i] && pa[j] == pa[i]) j++;
        out[(*out_cnt)++] = (efi_memory_descriptor){ pt[i], 0, RAM_BASE + (i << 12), 0, j - i, pa[i] };
        i = j;
    }
}

uint64_t orig_walk_memory_map_part0(void *domain, efi_memory_map_emit emit, void *data, size_t *count, uint64_t *key) {
    g_full_scans++;
    efi_memory_descriptor *buf = (efi_memory_descriptor *)malloc(TOTAL_PAGES * sizeof(*buf));
    size_t cnt = 0;
    build_truth_map((mock_domain *)domain, buf, &cnt);
    free(DOM_MAP_CACHE(domain));
    DOM_MAP_CACHE(domain) = buf;
    DOM_MAP_CACHE_CNT(domain) = cnt;
    DOM_MAP_CACHE_KEY(domain) = efi_inventory_generation() ^ (kexec_reserved_generation() << 48);
    for (size_t i = 0; emit && i < cnt; i++) emit(&buf[i], i, data);
    *count = cnt;
    *key = DOM_MAP_CACHE_KEY(domain);
    return EFI_SUCCESS;
}

typedef struct { efi_memory_descriptor out[TOTAL_PAGES]; size_t n; } cap_ctx;
static int cap_emit(const efi_memory_descriptor *d, size_t idx, void *data) {
    cap_ctx *c = (cap_ctx *)data;
    c->out[idx] = *d;
    c->n = idx + 1;
    return 0;
}

static uint32_t rng_s = 0x12345678U;
static uint32_t xrand(void) { rng_s ^= rng_s << 13; rng_s ^= rng_s >> 17; rng_s ^= rng_s << 5; return rng_s; }

int main(void) {
    mock_domain rt1, rt2;
    memset(&rt1, 0, sizeof(rt1));
    memset(&rt2, 0, sizeof(rt2));

    /* Put BOTH Runtime 1 and Runtime 2 into inventory_domains (offset 16) */
    klist *inv1 = (klist *)(rt1.raw + 16);
    klist *inv2 = (klist *)(rt2.raw + 16);
    inv1->prev = NULL; inv1->next = inv2;
    inv2->prev = inv1; inv2->next = NULL;
    inventory_domains = inv1;
    DOM_MEM_GEN(&rt1) = 7; DOM_ARENA_GEN(&rt1) = 1;

    /* Setup primary arena for rt2 at pages 100..164 (64 pages), including
     * a loaded PE image (EFI_ALLOCATION_IMAGE=4) with mixed .rdata(1)/.text(5)/.data(3) prots! */
    rt2.primary_mem = (mock_mem){ RAM_BASE + (100ULL << 12), 64ULL << 12 };
    rt2.primary_pages = 64;
    rt2.primary_free = 52;
    rt2.primary_records = (efi_page_record *)calloc(64, sizeof(efi_page_record));
    for (size_t i = 0; i < 4; i++) rt2.primary_records[i] = (efi_page_record){ 4U, 1U, 1U, 0, 0, 12 };   /* headers/.rdata R */
    for (size_t i = 4; i < 8; i++) rt2.primary_records[i] = (efi_page_record){ 4U, 1U, 5U, 0, 0, 12 };   /* .text RX */
    for (size_t i = 8; i < 12; i++) rt2.primary_records[i] = (efi_page_record){ 4U, 1U, 3U, 0, 0, 12 };  /* .data RW */

    /* Prepare 3 extra arenas that will be dynamically added in ascending order */
    mock_mem em[3] = {
        { RAM_BASE + (200ULL << 12), 64ULL << 12 },
        { RAM_BASE + (500ULL << 12), 64ULL << 12 },
        { RAM_BASE + (600ULL << 12), 64ULL << 12 },
    };
    mock_extra_arena ea[3];
    for (int i = 0; i < 3; i++) {
        memset(&ea[i], 0, sizeof(ea[i]));
        ea[i].mem = &em[i];
        ea[i].pages = 64;
        ea[i].free_pages = 64;
        ea[i].records = (efi_page_record *)calloc(64, sizeof(efi_page_record));
    }

    cap_ctx got;
    efi_memory_descriptor truth[TOTAL_PAGES];
    size_t cnt = 0, tcnt = 0;
    uint64_t key = 0;

    /* 1. Initial call: must do 1 full scan */
    assert(fast_walk_memory_map(&rt2, cap_emit, &got, &cnt, &key) == EFI_SUCCESS);
    assert(g_full_scans == 1);

    /* 2. 2,000 randomized tests with multi-domain active + monotonic arena growth! */
    int added = 0;
    for (int iter = 0; iter < 2000; iter++) {
        /* Grow arenas at iter 300, 700, 1200 */
        if ((iter == 300 || iter == 700 || iter == 1200) && added < 3) {
            if (added == 0) {
                DOM_ARENAS(&rt2) = &ea[0].node;
            } else {
                ea[added - 1].node.next = &ea[added].node;
                ea[added].node.prev = &ea[added - 1].node;
            }
            added++;
            DOM_ARENA_GEN(&rt2)++;
            g_inv_gen++;
        }
        /* Mutate random pages across primary + all active extra arenas */
        int which = xrand() % (1 + added);
        efi_page_record *recs = (which == 0) ? rt2.primary_records : ea[which - 1].records;
        for (int k = 0; k < 4; k++) {
            size_t p = (which == 0) ? (12U + (xrand() % 52U)) : (xrand() % 64U);
            if (xrand() & 1) {
                uint32_t src = 1U + (xrand() % 4U); /* PAGES, POOL, OWNED, IMAGE */
                recs[p].source = src;
                recs[p].type = (xrand() % 6U) + 1U;
                recs[p].prot = (src == 4U) ? ((uint32_t[]){1U, 3U, 5U}[xrand() % 3U])
                                           : ((recs[p].type == 6U) ? 3U : 7U);
            } else {
                recs[p].source = 0;
            }
        }
        g_inv_gen++;

        got.n = 0;
        assert(fast_walk_memory_map(&rt2, cap_emit, &got, &cnt, &key) == EFI_SUCCESS);
        build_truth_map(&rt2, truth, &tcnt);
        assert(cnt == tcnt && got.n == tcnt);
        assert(memcmp(got.out, truth, tcnt * sizeof(efi_memory_descriptor)) == 0);
        /* MUST STILL BE ONLY 1 FULL SCAN EVEN WITH 2 DOMAINS AND 3 ARENA GROWTHS!! */
        assert(g_full_scans == 1);
    }

    /* 3. Verify other-domain mutation forces safe full scan */
    DOM_MEM_GEN(&rt1)++;
    g_inv_gen++;
    assert(fast_walk_memory_map(&rt2, cap_emit, &got, &cnt, &key) == EFI_SUCCESS);
    assert(g_full_scans == 2);

    /* 4. Verify arena shrink forces safe full scan */
    ea[1].node.next = NULL; /* remove ea[2] */
    DOM_ARENA_GEN(&rt2)++;
    g_inv_gen++;
    got.n = 0;
    assert(fast_walk_memory_map(&rt2, cap_emit, &got, &cnt, &key) == EFI_SUCCESS);
    assert(g_full_scans == 3);
    build_truth_map(&rt2, truth, &tcnt);
    assert(cnt == tcnt && memcmp(got.out, truth, tcnt * sizeof(efi_memory_descriptor)) == 0);

    /* 4b. Verify failed AllocatePages (EFI_NOT_FOUND) forces immediate fresh full host RAM scan */
    uint64_t dummy_addr = RAM_BASE;
    g_alloc_ret = EFI_SUCCESS;
    assert(fast_alloc_pages_guard(&rt2, 2U, 1U, 1U, &dummy_addr) == EFI_SUCCESS);
    assert(fast_walk_memory_map(&rt2, cap_emit, &got, &cnt, &key) == EFI_SUCCESS);
    assert(g_full_scans == 3); /* stayed on fast path when AllocatePages succeeded */
    g_alloc_ret = 0x800000000000000eULL; /* EFI_NOT_FOUND */
    assert(fast_alloc_pages_guard(&rt2, 2U, 1U, 1U, &dummy_addr) == 0x800000000000000eULL);
    assert(fast_walk_memory_map(&rt2, cap_emit, &got, &cnt, &key) == EFI_SUCCESS);
    assert(g_full_scans == 4); /* MUST force full scan after EFI_NOT_FOUND! */
    assert(fast_walk_memory_map(&rt2, cap_emit, &got, &cnt, &key) == EFI_SUCCESS);
    assert(g_full_scans == 4); /* back on fast path afterwards! */

    /* 5. 3,000 randomized fast_choose_free tests */
    efi_arena_view v;
    efi_arena_primary(&rt2, &v);
    for (int iter = 0; iter < 3000; iter++) {
        rt2.primary_free = 0;
        for (size_t i = 0; i < 64; i++) {
            rt2.primary_records[i].source = (xrand() % 3 == 0) ? 1 : 0;
            if (!rt2.primary_records[i].source) rt2.primary_free++;
        }
        size_t pages = (xrand() % 8) + 1;
        uint32_t mode = xrand() & 1;
        uint64_t limit = mode ? (rt2.primary_mem.phys + ((uint64_t)((xrand() % 70) + 1) << 12) - 1) : ~0ULL;
        size_t got_idx = fast_choose_free(&v, mode, pages, limit);
        /* Brute-force oracle */
        size_t exp_idx = (size_t)-1;
        if (mode == 0) {
            for (size_t i = 0; i + pages <= 64; i++) {
                int ok = 1;
                for (size_t j = 0; j < pages; j++) if (rt2.primary_records[i + j].source) { ok = 0; break; }
                if (ok) { exp_idx = i; break; }
            }
        } else {
            for (size_t i = 64; i-- > 0; ) {
                if (i + pages > 64) continue;
                uint64_t end_addr = rt2.primary_mem.phys + ((i + pages) << 12) - 1;
                if (end_addr > limit) continue;
                int ok = 1;
                for (size_t j = 0; j < pages; j++) if (rt2.primary_records[i + j].source) { ok = 0; break; }
                if (ok) { exp_idx = i; break; }
            }
        }
        assert(got_idx == exp_idx);
    }

    printf("ALL 5000+ HOST UNIT TESTS PASSED (multi-domain + arena growth + shrink + choose_free, full_scans=%d)\n", g_full_scans);
    return 0;
}
