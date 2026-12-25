#include "check.h"

// provided by linker
extern byte text_end, kernel_end;
extern byte utext_start, urodata_start, udata_start, udata_end;
extern byte utext_lma, urodata_lma, udata_lma;

// distinct VPN[2], VPN[1], VPN[0] (3, 5, 7) expose level mix-ups
#define VA ((byte *) ((3UL << 30) | (5UL << 21) | (7UL << 12)))
#define PA ((byte *) 0x87654000UL) // any aligned PA; test tables are inert
static constexpr uint64 PERM = PTE_V | PTE_R | PTE_W | PTE_X | PTE_U;

// zeroed table; stays nullptr if kalloc fails (kmemset rejects nullptr)
static pte_t *new_root(void) {
    pte_t *t = (pte_t *) kalloc(1);
    kmemset((byte *) t, 0, PAGE_SIZE);
    return t;
}

static process noop(void) {
    return OK;
}

static bool maps_to(pte_t *root, byte *va, byte *pa, uint64 perm) {
    pte_t *p = pte_walk(root, va, false);
    return p != nullptr && PTE2PA(*p) == (uint64) pa
        && (*p & PERM) == (PTE_V | perm);
}

// L1 and L0 tables on the walk to va; false if va is unmapped
static bool walk_tables(pte_t *root, byte *va, byte *t[2]) {
    pte_t *p = pte_walk(root, va, false);
    t[0] = (byte *) PTE2PA(root[VPN_INDEX(2, va)]);
    t[1] = (byte *) PAGE_ROUND_DOWN((uint64) p);
    return p != nullptr;
}

// double free is ERR; a leaked table is reclaimed (OK) instead
static bool tables_freed(byte *t[2]) {
    bool a = kfree(t[0], 1) == ERR;
    bool b = kfree(t[1], 1) == ERR;
    return a && b;
}

static bool is_empty(pte_t *t) {
    for (uint64 i = 0; i < PAGE_SIZE / sizeof(pte_t); i++) {
        if (t[i] != 0) {
            return false;
        }
    }
    return true;
}

// live root from satp PPN (bits 43:0); nullptr unless it is a RAM page
static pte_t *kernel_root(void) {
    uint64 pa = (read_satp() & ((1UL << 44) - 1)) << 12;
    return pa >= KERNEL_BASE && pa < RAM_END ? (pte_t *) pa : nullptr;
}

static void satp_mode(void) {
    uint64 satp = read_satp();

    CHECK("vm_satp_mode_sv39",
          (satp & (0xFUL << 60)) == VM_SV39 && kernel_root() != nullptr);
}

static void kernel_wx(void) {
    uint64 end = (uint64) &text_end;
    pte_t *k = kernel_root();
    pte_t *t = pte_walk(k, (byte *) (end - PAGE_SIZE), false);
    pte_t *d = pte_walk(k, (byte *) end, false);

    bool ok = t != nullptr && d != nullptr
           && PTE2PA(*t) == end - PAGE_SIZE && PTE2PA(*d) == end
           && (*t & PERM) == (PTE_V | PTE_R | PTE_X)
           && (*d & PERM) == (PTE_V | PTE_R | PTE_W);

    CHECK("vm_kernel_text_data_wx", ok);
}

static void macros(void) {
    uint64 va = (uint64) VA | 0xABC;
    uint64 pa = 0xF0123456789000UL; // 56-bit PA, widest Sv39 allows
    uint64 pte = PA2PTE(pa);

    bool ok = VPN_INDEX(2, va) == 3 && VPN_INDEX(1, va) == 5
           && VPN_INDEX(0, va) == 7
           && VPN_INDEX(2, (1UL << 39) - 1) == 0x1FF
           && PTE2PA(pte) == pa && PTE2PA(pte | 0x3FF) == pa
           && PTE_FLAGS(pte) == 0 && (pte >> 54) == 0
           && PTE_FLAGS(pte | PTE_R | PTE_V) == (PTE_R | PTE_V)
           && PA2PTE(pa | 0xFFF) == pte;

    CHECK("vm_macros_sv39_layout", ok);
}

static void walk_null_paths(void) {
    pte_t *root = new_root();
    pte_t *a = pte_walk(nullptr, VA, true);
    pte_t *b = pte_walk(root, (byte *) (MAX_VIRT_ADDR + 1), true);
    pte_t *c = pte_walk(root, VA, false);

    bool ok = root != nullptr && a == nullptr && b == nullptr
           && c == nullptr && is_empty(root);
    kfree((byte *) root, 1);

    CHECK("pte_walk_null_paths_alloc_nothing", ok);
}

// Sv39: bits 63:39 must equal bit 38, so 1 << 38 is not a valid VA
static void walk_max_va(void) {
    pte_t *root = new_root();
    pte_t *p = pte_walk(root, (byte *) MAX_VIRT_ADDR, true);

    bool ok = root != nullptr && p == nullptr && is_empty(root);
    kfree((byte *) root, 1);

    CHECK("pte_walk_rejects_max_virt_addr", ok);
}

static void walk_alloc(void) {
    pte_t *root = new_root();
    pte_t *p = pte_walk(root, VA, true);
    pte_t *again = pte_walk(root, VA, false);
    pte_t *next = pte_walk(root, VA + PAGE_SIZE, false);

    bool ok = p != nullptr && again == p && next == p + 1
           && is_empty((pte_t *) PAGE_ROUND_DOWN((uint64) p))
           && (root[VPN_INDEX(2, VA)] & PERM) == PTE_V;
    kfree((byte *) root, 1);

    CHECK("pte_walk_alloc_builds_path", ok);
}

static void map_bad_args(void) {
    pte_t *root = new_root();
    status_code a = map_pages(nullptr, VA, PA, 1, PTE_R);
    // distinct pages: a broken check must not reach the remap panic
    status_code b = map_pages(root, VA + PAGE_SIZE / 2, PA, 1, PTE_R);
    status_code c = map_pages(root, VA + PAGE_SIZE, PA + 1, 1, PTE_R);

    bool ok = root != nullptr && a == ERR && b == ERR && c == ERR
           && is_empty(root);
    kfree((byte *) root, 1);

    CHECK("map_pages_rejects_bad_args", ok);
}

static void map_zero_pages(void) {
    pte_t *root = new_root();
    // OK vs ERR for n == 0 is undocumented; only "maps nothing" is asserted
    (void) map_pages(root, VA, PA, 0, PTE_R);

    bool ok = root != nullptr && is_empty(root);
    kfree((byte *) root, 1);

    CHECK("map_pages_zero_pages_maps_nothing", ok);
}

static void map_exact(void) {
    pte_t *root = new_root();
    status_code r = map_pages(root, VA, PA, 2, PTE_R | PTE_W);
    pte_t *p = pte_walk(root, VA, false);

    uint64 rw = PTE_V | PTE_R | PTE_W;
    bool ok = r == OK && p != nullptr
           && PTE2PA(p[0]) == (uint64) PA && (p[0] & PERM) == rw
           && PTE2PA(p[1]) == (uint64) PA + PAGE_SIZE
           && (p[1] & PERM) == rw
           && p[-1] == 0 && p[2] == 0;
    kfree((byte *) root, 1);

    CHECK("map_pages_maps_exactly_n", ok);
}

static void user_image_layout(void) {
    uint64 ro = &urodata_start - &utext_start;
    uint64 da = &udata_start - &utext_start;
    uint64 total = &udata_end - &utext_start;

    bool ok = (uint64) &utext_start == VIRT_USER_BASE
           && (uint64) &utext_lma % PAGE_SIZE == 0
           && (uint64) (&urodata_lma - &utext_lma) == ro
           && (uint64) (&udata_lma - &utext_lma) == da
           && (uint64) &utext_lma + total <= (uint64) &kernel_end;

    CHECK("user_image_lma_mirrors_vma", ok);
}

static void free_table(void) {
    pte_t *root = new_root();
    pte_t *s0 = new_root();
    pte_t *s2 = new_root();
    byte *leaf = kalloc(1);
    byte *top = (byte *) (MAX_VIRT_ADDR - PAGE_SIZE);
    byte *lo[2], *hi[2];

    bool ok = root && s0 && s2 && leaf;
    if (ok) {
        root[0] = PA2PTE(s0) | PTE_V;
        root[2] = PA2PTE(s2) | PTE_V;
        ok &= map_pages(root, (byte *) VIRT_USER_BASE, leaf, 1,
                        PTE_U | PTE_R) == OK;
        ok &= map_pages(root, top, leaf, 1, PTE_U | PTE_R) == OK;
        ok &= walk_tables(root, (byte *) VIRT_USER_BASE, lo);
        ok &= walk_tables(root, top, hi);
        ok &= free_page_table(root) == OK;

        CHECK("free_page_table_frees_root", kfree((byte *) root, 1) == ERR);
        CHECK("free_page_table_frees_private_tables",
              ok && tables_freed(lo) && tables_freed(hi));
        // spared slots stay allocated, so the first free succeeds
        CHECK("free_page_table_spares_slots_0_2",
              kfree((byte *) s0, 1) == OK && kfree((byte *) s2, 1) == OK);
    } else {
        CHECK("free_page_table_setup", false);
        kfree((byte *) s0, 1);
        kfree((byte *) s2, 1);
    }
    kfree(leaf, 1);
}

static void grow_heap_contract(void) {
    struct ProcessTableEntry *p = &g_process_table[curr_pid];
    pte_t *r = p->page_table_root;
    int32 saved = p->n_heap_pages;

    p->n_heap_pages = 1;
    bool units = grow_heap(r, 1) != nullptr && p->n_heap_pages == 2
              && grow_heap(r, PAGE_SIZE) != nullptr && p->n_heap_pages == 3;
    p->n_heap_pages = saved;
    CHECK("grow_heap_units_are_pages", units);

    p->n_heap_pages = 1;
    bool zero = grow_heap(r, 0) != nullptr && p->n_heap_pages == 1;
    p->n_heap_pages = saved;
    CHECK("grow_heap_zero_noop", zero);

    p->n_heap_pages = 2;
    bool shrink = grow_heap(r, -(int64) PAGE_SIZE) != nullptr
               && p->n_heap_pages == 1;
    p->n_heap_pages = saved;
    CHECK("grow_heap_shrink_valid", shrink);

    p->n_heap_pages = 1;
    bool under = grow_heap(r, -(int64) (2 * PAGE_SIZE)) == nullptr
              && p->n_heap_pages == 1
              && grow_heap(r, INT64_MIN) == nullptr
              && p->n_heap_pages == 1;
    p->n_heap_pages = saved;
    CHECK("grow_heap_rejects_underflow", under);

    p->n_heap_pages = 1;
    int64 huge = ((int64) INT32_MAX) * (int64) PAGE_SIZE;
    bool over = grow_heap(r, huge) == nullptr && p->n_heap_pages == 1;
    p->n_heap_pages = saved;
    CHECK("grow_heap_rejects_overflow", over);
}

void test_vm(void) {
    satp_mode();
    kernel_wx();
    macros();
    walk_null_paths();
    walk_max_va();
    walk_alloc();
    map_bad_args();
    map_zero_pages();
    map_exact();
    user_image_layout();
    free_table();
    grow_heap_contract();
}

void test_uvm(void) {
    uint64 base = used_page_count();
    pid a = create(noop, true, 10, 2, 1, "ua", 0);
    pid b = create(noop, true, 10, 2, 1, "ub", 0);
    CHECK("create_user_proc", validpid(a) && validpid(b));
    if (!validpid(a) || !validpid(b)) {
        return;
    }

    struct ProcessTableEntry *ea = &g_process_table[a];
    struct ProcessTableEntry *eb = &g_process_table[b];
    pte_t *r = ea->page_table_root, *rb = eb->page_table_root;
    byte *img = ea->data.image_start, *imb = eb->data.image_start;
    byte *stk = ea->stack_base, *hp = ea->heap_start;
    byte *top = (byte *) (MAX_VIRT_ADDR - PAGE_SIZE);
    uint64 n = (&udata_end - &utext_start) / PAGE_SIZE;
    uint64 off_ro = &urodata_start - &utext_start;
    uint64 off_d = &udata_start - &utext_start;
    uint64 rw = PTE_U | PTE_R | PTE_W;

    bool slots = r != kernel_page_table && r[0] == kernel_page_table[0]
              && r[2] == kernel_page_table[2];
    // slot 1: trap frame at TRAP_FRAME_ADDR (vm.c:156-163)
    for (uint64 i = 0; i < PAGE_SIZE / sizeof(pte_t); i++) {
        slots &= ((r[i] & PTE_V) != 0) == (i <= 3 || i == 255);
    }
    CHECK("uvm_root_layout_shares_kernel_slots", slots);

    // S-only (no U): a user-writable frame could forge kernel_trap
    CHECK("uvm_trap_frame_kernel_only",
          maps_to(r, (byte *) TRAP_FRAME_ADDR, ea->data.trap_frame_page,
                  PTE_R | PTE_W));

    bool image = ea->data.n_pages == n
              && maps_to(r, &utext_start, img, PTE_U | PTE_R | PTE_X)
              && maps_to(r, &urodata_start, img + off_ro, PTE_U | PTE_R)
              && maps_to(r, &udata_start, img + off_d, rw);
    for (uint64 i = 0; image && i < n * PAGE_SIZE; i++) {
        image &= img[i] == (&utext_lma)[i];
    }
    CHECK("uvm_image_private_copy_of_lma", image);

    CHECK("uvm_udata_private_per_process",
          imb != img && maps_to(rb, &udata_start, imb + off_d, rw));

    pte_t *guard = pte_walk(r, top - 2 * PAGE_SIZE, false);
    CHECK("uvm_stack_heap_and_guard",
          maps_to(r, top, stk + PAGE_SIZE, rw)
          && maps_to(r, top - PAGE_SIZE, stk, rw)
          && (guard == nullptr || (*guard & PTE_V) == 0)
          && maps_to(r, &udata_end, hp, rw));

    byte *lo[2], *hi[2], *tf[2];
    byte *ks = ea->kernel_stack, *fp = ea->data.trap_frame_page;
    bool walked = walk_tables(r, &utext_start, lo) & walk_tables(r, top, hi);
    bool tf_walked = walk_tables(r, (byte *) TRAP_FRAME_ADDR, tf);
    bool k = kill(a) == OK;
    bool freed = kfree((byte *) r, 1) == ERR && kfree(img, n) == ERR;
    bool lo_freed = tables_freed(lo);
    bool hi_freed = tables_freed(hi);
    CHECK("kill_user_proc_frees_tables_and_image",
          walked && k && freed && lo_freed && hi_freed);
    // roadmap 1.5 "teardown frees everything", incl. Phase 2 allocations
    bool tf_freed = tables_freed(tf);
    bool ks_freed = kfree(ks, 1) == ERR;
    bool fp_freed = kfree(fp, 1) == ERR;
    CHECK("kill_user_proc_frees_kstack_and_frame",
          tf_walked && tf_freed && ks_freed && fp_freed);
    uint64 krw = PTE_R | PTE_W;
    byte *ram1 = (byte *) RAM_END - 2 * PAGE_SIZE;
    byte *ram2 = (byte *) RAM_END - PAGE_SIZE;
    CHECK("uvm_kill_keeps_kernel_mappings",
          maps_to(kernel_page_table, usable_pages_start,
                  usable_pages_start, krw)
          && maps_to(kernel_page_table, ram1, ram1, krw)
          && maps_to(kernel_page_table, ram2, ram2, krw));
    CHECK("uvm_kill_frees_stack_and_heap",
          kfree(stk, 2) == ERR && kfree(hp, 1) == ERR);
    kill(b);
    CHECK("uvm_kill_restores_used_pages", used_page_count() == base);
}
