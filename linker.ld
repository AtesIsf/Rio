/* Linker for QEMU, taken from the OSdev wiki */

ENTRY(start);

/* qemu loads ram from here */
. = 0x80000000;

SECTIONS {
	/* kernel (VMA == LMA, identity mapped) */

	/* objects from src/user are excluded here and placed further down */
	.text : ALIGN(4K) {
		*(.init);
		EXCLUDE_FILE(*/user/\*) *(.text .text.*);
		. = ALIGN(4K);
		PROVIDE(text_end = .);
	}
	.bss : ALIGN(4K) {
		PROVIDE(bss_start = .);
		EXCLUDE_FILE(*/user/\*) *(.bss .bss.* .sbss .sbss.* COMMON);
		. += 4096;
		PROVIDE(stack_top = .);
		. += 4096;
		PROVIDE(global_pointer = .);
		PROVIDE(bss_end = .);
	}
	.rodata : ALIGN(4K) {
		EXCLUDE_FILE(*/user/\*) *(.rodata .rodata.* .srodata .srodata.*);
	}
	.data : ALIGN(4K) {
		EXCLUDE_FILE(*/user/\*) *(.data .data.* .sdata .sdata.*);
	}

	/* user (VMA in root slot 3, LMA after the kernel) */

	/**
     * runs at 0xC0000000 in every process table (U=1). stored in RAM right
	 * after the kernel. Each section is page-aligned at both ends because
	 * it is mapped with its own permissions.
     */
	.utext 0xC0000000 : AT(ALIGN(LOADADDR(.data) + SIZEOF(.data), 4K)) {
		PROVIDE(utext_start = .);
		*/user/\*(.text .text.*);
		. = ALIGN(4K);
		PROVIDE(utext_end = .);
	}
	/* shared between processes: mapped U|R */
	.urodata : ALIGN(4K) {
		PROVIDE(urodata_start = .);
		*/user/\*(.rodata .rodata.* .srodata .srodata.*);
		. = ALIGN(4K);
		PROVIDE(urodata_end = .);
	}
	/* copied per process: mapped U|R|W. bss is stored as zeros so one copy
	 * of the whole section initializes both data and bss */
	.udata : ALIGN(4K) {
		PROVIDE(udata_start = .);
		*/user/\*(.data .data.* .sdata .sdata.*);
		*/user/\*(.bss .bss.* .sbss .sbss.* COMMON);
		. = ALIGN(4K);
		PROVIDE(udata_end = .);
	}

	/* physical (load) addresses of the user sections, for create() */
	PROVIDE(utext_lma = LOADADDR(.utext));
	PROVIDE(urodata_lma = LOADADDR(.urodata));
	PROVIDE(udata_lma = LOADADDR(.udata));

	/* user heap starts here (virtual) */
	PROVIDE(uimage_end = udata_end);

	/* first physical byte after everything loaded; kalloc starts above it */
	PROVIDE(kernel_end = ALIGN(LOADADDR(.udata) + SIZEOF(.udata), 4K));
}
