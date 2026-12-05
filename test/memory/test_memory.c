#include "check.h"

extern byte kernel_end;
extern byte text_end;

// same formula as mem_init: the first managed page holds the bitmap
#define META (PAGE_ROUND_UP((uint64) &kernel_end))

static bool overlaps(byte *a, int32 na, byte *b, int32 nb) {
    return a < b + nb * PAGE_SIZE && b < a + na * PAGE_SIZE;
}

static void bad_args(void) {
    byte *a = kalloc(1);

    bool ok = a != nullptr;
    ok &= kalloc(0) == nullptr;
    ok &= kalloc(-1) == nullptr;
    ok &= kfree(nullptr, 1) == ERR;
    ok &= kfree(a, 0) == ERR;
    ok &= kfree(a, -1) == ERR;
    bool freed = kfree(a, 1) == OK;

    CHECK("mem_rejects_bad_args", ok && freed);
}

static void alloc_aligned_disjoint(void) {
    byte *a = kalloc(1);
    byte *b = kalloc(3);
    byte *c = kalloc(1);

    bool ok = a != nullptr && b != nullptr && c != nullptr;
    byte *blk[3] = { a, b, c };
    int32 len[3] = { 1, 3, 1 };
    for (int32 i = 0; i < 3; i++) {
        ok &= (uint64) blk[i] % PAGE_SIZE == 0;
        ok &= (uint64) blk[i] >= META + PAGE_SIZE;
        ok &= (uint64) blk[i] + len[i] * PAGE_SIZE <= RAM_END;
        for (int32 j = i + 1; j < 3; j++) {
            ok &= !overlaps(blk[i], len[i], blk[j], len[j]);
        }
    }
    kfree(a, 1);
    kfree(b, 3);
    kfree(c, 1);

    CHECK("kalloc_aligned_in_ram_disjoint", ok);
}

static void double_free(void) {
    byte *a = kalloc(1);

    status_code f1 = kfree(a, 1);
    status_code f2 = kfree(a, 1);

    CHECK("kfree_double_free_rejected", f1 == OK && f2 == ERR);
}

static void partial_overlap(void) {
    byte *a = kalloc(2);

    status_code tail = kfree(a + PAGE_SIZE, 1);
    status_code both = kfree(a, 2);
    status_code head = kfree(a, 1);

    CHECK("kfree_partial_overlap_atomic",
          tail == OK && both == ERR && head == OK);
}

static void outside_ram(void) {
    status_code end = kfree((byte *) RAM_END, 1);
    status_code base = kfree((byte *) KERNEL_BASE, 1);

    CHECK("kfree_rejects_outside_ram", end == ERR && base == ERR);
}

static void metadata_page(void) {
    intmask mask = interrupt_save();
    status_code r = kfree((byte *) META, 1);
    if (r == OK) {
        (void) kalloc(1); // first-fit re-marks the meta page; never use it
    }
    interrupt_restore(mask);

    CHECK("kfree_rejects_metadata_page", r == ERR);
}

static void oversize(void) {
    byte *p = kalloc(RAM_SIZE / PAGE_SIZE + 1);
    if (p != nullptr) {
        kfree(p, (RAM_END - (uint64) p) / PAGE_SIZE);
    }

    CHECK("kalloc_oversize_fails", p == nullptr);
}

static void text_end_aligned(void) {
    uint64 t = (uint64) &text_end;

    CHECK("text_end_page_aligned",
          t % PAGE_SIZE == 0 && t > KERNEL_BASE &&
          t <= (uint64) &kernel_end);
}

// kalloc/kfree move used_page_count() by exactly n; masked so no
// other process allocates or frees between the reads
static void used_pages_track_n(void) {
    intmask mask = interrupt_save();
    uint64 u0 = used_page_count();
    byte *a = kalloc(3);
    uint64 u1 = used_page_count();
    status_code f = kfree(a, 3);
    uint64 u2 = used_page_count();
    interrupt_restore(mask);

    CHECK("used_pages_kalloc_adds_n", a != nullptr && u1 == u0 + 3);
    CHECK("used_pages_kfree_subtracts_n", f == OK && u2 == u0);
}

// rejected calls return before the count moves
static void used_pages_rejects(void) {
    intmask mask = interrupt_save();
    byte *a = kalloc(2);
    status_code tail = kfree(a + PAGE_SIZE, 1);
    uint64 u0 = used_page_count();
    bool fail = kalloc(0) == nullptr && kalloc(-1) == nullptr
             && kalloc(RAM_SIZE / PAGE_SIZE + 1) == nullptr;
    uint64 u1 = used_page_count();
    status_code twice = kfree(a + PAGE_SIZE, 1); // double free
    status_code both = kfree(a, 2); // second page already free
    uint64 u2 = used_page_count();
    status_code head = kfree(a, 1);
    interrupt_restore(mask);

    CHECK("used_pages_failed_kalloc_keeps", fail && u1 == u0);
    CHECK("used_pages_rejected_kfree_keeps", a != nullptr && tail == OK
          && twice == ERR && both == ERR && head == OK && u2 == u0);
}

// mem_init: the kernel image below META counts as used, plus one
// page per set bit of the page bitmap at META
static void used_pages_match_bitmap(void) {
    const byte *bm = (const byte *) META;
    uint64 set = 0;
    intmask mask = interrupt_save();
    for (uint64 i = 0; i < (RAM_END - META) / PAGE_SIZE; i++) {
        set += (bm[i / 8] >> (i % 8)) & 1;
    }
    uint64 used = used_page_count();
    interrupt_restore(mask);

    CHECK("used_pages_image_plus_bitmap",
          used == (META - KERNEL_BASE) / PAGE_SIZE + set);
}

void test_memory(void) {
    bad_args();
    alloc_aligned_disjoint();
    double_free();
    partial_overlap();
    outside_ram();
    metadata_page();
    oversize();
    text_end_aligned();
    used_pages_track_n();
    used_pages_rejects();
    used_pages_match_bitmap();
}
