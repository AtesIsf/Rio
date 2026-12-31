#include "check.h"

static constexpr uint64 RW_U = PTE_U | PTE_R | PTE_W;
static constexpr uint64 RX_U = PTE_U | PTE_R | PTE_X;
static constexpr uint64 RW_K = PTE_R | PTE_W;
static constexpr uint64 FL_MASK = 0x3FF;

static pte_t *new_proc_root(void) {
    pte_t *root = (pte_t *) kalloc(1);
    if (root == nullptr) {
        return nullptr;
    }
    kmemset((byte *) root, 0, PAGE_SIZE);
    root[0] = kernel_page_table[0];
    root[2] = kernel_page_table[2];
    return root;
}

static bool root_empty_user(pte_t *root) {
    for (uint64 i = 0; i < 512; i++) {
        if (i != 0 && i != 2 && root[i] != 0) {
            return false;
        }
    }
    return true;
}

static void fill_pat(byte *p, byte seed) {
    for (uint64 i = 0; i < PAGE_SIZE; i++) {
        p[i] = (byte) (((i * 7 + seed) & 0xFF) | 1);
    }
}

static bool check_pat(byte *p, byte seed) {
    for (uint64 i = 0; i < PAGE_SIZE; i++) {
        if (p[i] != (byte) (((i * 7 + seed) & 0xFF) | 1)) {
            return false;
        }
    }
    return true;
}

static bool in_usable_ram(byte *pa) {
    return pa >= usable_pages_start
        && (uint64) pa + PAGE_SIZE <= RAM_END;
}

static bool maps_to_pa(pte_t *root, byte *va, byte *pa, uint64 flags) {
    pte_t *p = pte_walk(root, va, false);
    return p != nullptr && (*p & PTE_V) != 0
        && PTE2PA(*p) == (uint64) pa
        && PTE_FLAGS(*p) == (flags | PTE_V);
}

static void reject_bad_args(void) {
    pte_t *root = new_proc_root();
    pte_t *saved = g_process_table[curr_pid].page_table_root;
    intmask mask = interrupt_save();
    g_process_table[curr_pid].page_table_root = root;

    uint64 base = used_page_count();
    bool ok = root != nullptr;
    ok &= migrate_pages(nullptr, 1) == ERR;
    ok &= migrate_pages((byte *) MAX_VIRT_ADDR, 1) == ERR;
    ok &= migrate_pages((byte *) (MAX_VIRT_ADDR + 1), 1) == ERR;
    ok &= migrate_pages((byte *) VIRT_USER_BASE, 0) == ERR;
    ok &= migrate_pages((byte *) VIRT_USER_BASE, 1) == ERR;
    ok &= root_empty_user(root);
    ok &= used_page_count() == base;

    g_process_table[curr_pid].page_table_root = saved;
    interrupt_restore(mask);
    (void) free_page_table(root);
    CHECK("migrate_rejects_bad_args", ok);
}

static void reject_invalid_pte(void) {
    pte_t *root = new_proc_root();
    byte *va = (byte *) VIRT_USER_BASE;
    byte *p0 = kalloc(1);
    bool ok = root != nullptr && p0 != nullptr
           && map_pages(root, va, p0, 1, RW_U) == OK;

    pte_t *saved = g_process_table[curr_pid].page_table_root;
    intmask mask = interrupt_save();
    g_process_table[curr_pid].page_table_root = root;

    uint64 base = used_page_count();
    status_code r = migrate_pages(va + PAGE_SIZE, 1);
    pte_t *p_next = pte_walk(root, va + PAGE_SIZE, false);
    ok &= r == ERR && p_next != nullptr && *p_next == 0;
    ok &= maps_to_pa(root, va, p0, RW_U);
    ok &= used_page_count() == base;

    g_process_table[curr_pid].page_table_root = saved;
    interrupt_restore(mask);
    (void) unmap_pages(root, va, 2, true);
    (void) free_page_table(root);
    CHECK("migrate_rejects_invalid_pte", ok);
}

static void reject_unaligned_va(void) {
    pte_t *root = new_proc_root();
    byte *va = (byte *) VIRT_USER_BASE;
    byte *p0 = kalloc(1);
    if (p0 != nullptr) {
        fill_pat(p0, 0x37);
    }
    bool ok = root != nullptr && p0 != nullptr
           && map_pages(root, va, p0, 1, RW_U) == OK;

    pte_t *saved = g_process_table[curr_pid].page_table_root;
    intmask mask = interrupt_save();
    g_process_table[curr_pid].page_table_root = root;

    uint64 base = used_page_count();
    status_code r = migrate_pages(va + PAGE_SIZE / 2, 1);
    ok &= r == ERR && maps_to_pa(root, va, p0, RW_U);
    ok &= check_pat(p0, 0x37) && used_page_count() == base;

    g_process_table[curr_pid].page_table_root = saved;
    interrupt_restore(mask);
    (void) unmap_pages(root, va, 1, true);
    (void) free_page_table(root);
    CHECK("migrate_rejects_unaligned_va", ok);
}

static void single_page_copy_and_flags(void) {
    pte_t *root = new_proc_root();
    byte *va1 = (byte *) VIRT_USER_BASE;
    byte *va2 = va1 + 2 * PAGE_SIZE;
    byte *p1 = kalloc(1);
    byte *p2 = kalloc(1);
    if (p1 != nullptr) {
        fill_pat(p1, 0x13);
    }
    if (p2 != nullptr) {
        fill_pat(p2, 0x51);
    }
    bool ok = root != nullptr && p1 != nullptr && p2 != nullptr;
    ok &= map_pages(root, va1, p1, 1, RW_U) == OK;
    ok &= map_pages(root, va2, p2, 1, RX_U) == OK;

    pte_t *saved = g_process_table[curr_pid].page_table_root;
    intmask mask = interrupt_save();
    g_process_table[curr_pid].page_table_root = root;

    uint64 base = used_page_count();
    status_code r1 = migrate_pages(va1, 1);
    pte_t *q1 = pte_walk(root, va1, false);
    byte *np1 = q1 != nullptr ? (byte *) PTE2PA(*q1) : nullptr;
    ok &= r1 == OK && q1 != nullptr && in_usable_ram(np1) && np1 != p1;
    ok &= np1 != nullptr && check_pat(np1, 0x13);
    ok &= q1 != nullptr && (PTE_FLAGS(*q1) & FL_MASK) == (RW_U | PTE_V);
    ok &= kfree(p1, 1) == ERR && used_page_count() == base;

    // check r1 before r2: r2 is free to reuse p1 after r1 frees it
    status_code r2 = migrate_pages(va2, 1);
    pte_t *q2 = pte_walk(root, va2, false);
    byte *np2 = q2 != nullptr ? (byte *) PTE2PA(*q2) : nullptr;
    ok &= r2 == OK && q2 != nullptr && in_usable_ram(np2) && np2 != p2;
    ok &= np2 != nullptr && check_pat(np2, 0x51);
    ok &= q2 != nullptr && (PTE_FLAGS(*q2) & FL_MASK) == (RX_U | PTE_V);
    ok &= kfree(p2, 1) == ERR && used_page_count() == base;

    g_process_table[curr_pid].page_table_root = saved;
    interrupt_restore(mask);
    (void) unmap_pages(root, va1, 3, true);
    (void) free_page_table(root);
    CHECK("migrate_single_page_copy_and_flags", ok);
}

static void noncontig_to_contig(void) {
    pte_t *root = new_proc_root();
    byte *va = (byte *) VIRT_USER_BASE;
    byte *p0 = kalloc(1);
    byte *s0 = kalloc(1);
    byte *p1 = kalloc(1);
    byte *s1 = kalloc(1);
    byte *p2 = kalloc(1);
    byte *pages[3] = { p0, p1, p2 };
    byte seeds[3] = { 0x11, 0x22, 0x33 };

    bool ok = root != nullptr && s0 != nullptr && s1 != nullptr;
    for (int32 i = 0; i < 3; i++) {
        ok &= pages[i] != nullptr;
        if (pages[i] != nullptr) {
            fill_pat(pages[i], seeds[i]);
            ok &= map_pages(root, va + i * PAGE_SIZE,
                            pages[i], 1, RW_U) == OK;
        }
    }
    if (s0 != nullptr) {
        fill_pat(s0, 0xA5);
    }
    if (s1 != nullptr) {
        fill_pat(s1, 0x5A);
    }

    pte_t *saved = g_process_table[curr_pid].page_table_root;
    intmask mask = interrupt_save();
    g_process_table[curr_pid].page_table_root = root;

    uint64 base = used_page_count();
    status_code r = migrate_pages(va, 3);
    pte_t *q0 = pte_walk(root, va, false);
    byte *np0 = q0 != nullptr ? (byte *) PTE2PA(*q0) : nullptr;

    ok &= r == OK && q0 != nullptr && in_usable_ram(np0);
    for (int32 i = 0; i < 3; i++) {
        pte_t *qi = pte_walk(root, va + i * PAGE_SIZE, false);
        byte *npi = np0 != nullptr ? np0 + i * PAGE_SIZE : nullptr;
        ok &= qi != nullptr && (*qi & PTE_V) != 0;
        ok &= npi != nullptr && PTE2PA(*qi) == (uint64) npi;
        ok &= npi != nullptr && check_pat(npi, seeds[i]);
        ok &= kfree(pages[i], 1) == ERR;
    }
    ok &= used_page_count() == base;
    ok &= s0 != nullptr && check_pat(s0, 0xA5) && kfree(s0, 1) == OK;
    ok &= s1 != nullptr && check_pat(s1, 0x5A) && kfree(s1, 1) == OK;

    g_process_table[curr_pid].page_table_root = saved;
    interrupt_restore(mask);
    (void) unmap_pages(root, va, 3, true);
    (void) free_page_table(root);
    CHECK("migrate_noncontig_to_contig", ok);
}

static void reject_partial_unmapped(void) {
    pte_t *root = new_proc_root();
    byte *va = (byte *) VIRT_USER_BASE;
    byte *p0 = kalloc(1);
    if (p0 != nullptr) {
        fill_pat(p0, 0x71);
    }
    bool ok = root != nullptr && p0 != nullptr
           && map_pages(root, va, p0, 1, RW_U) == OK;

    pte_t *saved = g_process_table[curr_pid].page_table_root;
    intmask mask = interrupt_save();
    g_process_table[curr_pid].page_table_root = root;

    uint64 base = used_page_count();
    status_code r = migrate_pages(va, 2);
    pte_t *p1 = pte_walk(root, va + PAGE_SIZE, false);
    ok &= r == ERR && maps_to_pa(root, va, p0, RW_U);
    ok &= check_pat(p0, 0x71) && p1 != nullptr && *p1 == 0;
    ok &= used_page_count() == base;

    g_process_table[curr_pid].page_table_root = saved;
    interrupt_restore(mask);
    (void) unmap_pages(root, va, 2, true);
    (void) free_page_table(root);
    CHECK("migrate_rejects_partial_unmapped", ok);
}

static void range_past_max_va_atomic(void) {
    pte_t *root = new_proc_root();
    byte *va = (byte *) (MAX_VIRT_ADDR - PAGE_SIZE);
    byte *p0 = kalloc(1);
    if (p0 != nullptr) {
        fill_pat(p0, 0x93);
    }
    bool ok = root != nullptr && p0 != nullptr
           && map_pages(root, va, p0, 1, RW_U) == OK;

    pte_t *saved = g_process_table[curr_pid].page_table_root;
    intmask mask = interrupt_save();
    g_process_table[curr_pid].page_table_root = root;

    uint64 base = used_page_count();
    status_code r = migrate_pages(va, 2);
    ok &= r == ERR && maps_to_pa(root, va, p0, RW_U);
    ok &= check_pat(p0, 0x93) && used_page_count() == base;

    g_process_table[curr_pid].page_table_root = saved;
    interrupt_restore(mask);
    (void) unmap_pages(root, va, 1, true);
    (void) free_page_table(root);
    CHECK("migrate_range_past_max_va_atomic", ok);
}

static void kernel_proc_page(void) {
    pte_t *kroot = kernel_page_table;
    byte *va = (byte *) VIRT_USER_BASE;
    byte *p0 = kalloc(1);
    if (p0 != nullptr) {
        fill_pat(p0, 0x61);
    }
    bool ok = g_process_table[curr_pid].page_table_root == kroot
           && p0 != nullptr && map_pages(kroot, va, p0, 1, RW_K) == OK;

    uint64 base = used_page_count();
    status_code r = migrate_pages(va, 1);
    pte_t *q = pte_walk(kroot, va, false);
    byte *np = q != nullptr ? (byte *) PTE2PA(*q) : nullptr;

    ok &= r == OK && q != nullptr && in_usable_ram(np) && np != p0;
    ok &= np != nullptr && check_pat(np, 0x61);
    ok &= q != nullptr && (PTE_FLAGS(*q) & FL_MASK) == (RW_K | PTE_V);
    ok &= kfree(p0, 1) == ERR && used_page_count() == base;

    (void) unmap_pages(kroot, va, 1, true);
    sfence_vma();
    CHECK("migrate_kernel_proc_page", ok);
}

static void preserves_mixed_flags(void) {
    pte_t *root = new_proc_root();
    byte *va = (byte *) VIRT_USER_BASE;
    byte *p0 = kalloc(1);
    byte *p1 = kalloc(1);
    if (p0 != nullptr) {
        fill_pat(p0, 0x24);
    }
    if (p1 != nullptr) {
        fill_pat(p1, 0x42);
    }
    bool ok = root != nullptr && p0 != nullptr && p1 != nullptr
           && map_pages(root, va, p0, 1, RX_U) == OK
           && map_pages(root, va + PAGE_SIZE, p1, 1, RW_U) == OK;

    pte_t *saved = g_process_table[curr_pid].page_table_root;
    intmask mask = interrupt_save();
    g_process_table[curr_pid].page_table_root = root;

    uint64 base = used_page_count();
    status_code r = migrate_pages(va, 2);
    pte_t *q0 = pte_walk(root, va, false);
    pte_t *q1 = pte_walk(root, va + PAGE_SIZE, false);
    byte *np0 = q0 != nullptr ? (byte *) PTE2PA(*q0) : nullptr;
    byte *np1 = q1 != nullptr ? (byte *) PTE2PA(*q1) : nullptr;

    ok &= r == OK && np0 != nullptr && in_usable_ram(np0) && np0 != p0;
    ok &= np1 == np0 + PAGE_SIZE && check_pat(np0, 0x24)
       && check_pat(np1, 0x42);
    ok &= q0 != nullptr && (PTE_FLAGS(*q0) & FL_MASK) == (RX_U | PTE_V);
    ok &= q1 != nullptr && (PTE_FLAGS(*q1) & FL_MASK) == (RW_U | PTE_V);
    ok &= kfree(p0, 1) == ERR && kfree(p1, 1) == ERR
       && used_page_count() == base;

    g_process_table[curr_pid].page_table_root = saved;
    interrupt_restore(mask);
    (void) unmap_pages(root, va, 2, true);
    (void) free_page_table(root);
    CHECK("migrate_preserves_mixed_flags", ok);
}

void test_migration(void) {
    reject_bad_args();
}

void test_migration_tail(void) {
    reject_invalid_pte();
    reject_unaligned_va();
    single_page_copy_and_flags();
    noncontig_to_contig();
    reject_partial_unmapped();
    range_past_max_va_atomic();
    kernel_proc_page();
    preserves_mixed_flags();
}
