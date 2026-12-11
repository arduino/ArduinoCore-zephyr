/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

ENTRY(entry_point)
SECTIONS {
    /DISCARD/ : {
        *(.ARM.attributes)
        *(.ARM.attributes.*)
        *(.ARM.extidx)
        *(.ARM.extidx.*)
        *(.comment)
        *(.comment.*)
        *(.llvmbc)
        *(.llvmcmd)
        /* e.g. the build ID added by host toolchains: unused, and placed at
           the start of FLASH, where the entry point is expected */
        *(.note .note.*)
    }

    /* the loader jumps to the start of FLASH: an explicit address keeps the
       section start from being rounded up to its largest input alignment */
    .text ORIGIN(FLASH) : {
        KEEP (*(.entry_point))
        *(.text)
        *(.stub)
        *(.text*)
        *(.text.*)
        *(.text._*)

        /* linker-generated ARM veneers, empty when nothing needs them */
        *(.glue_7) *(.glue_7t) *(.vfp11_veneer) *(.v4_bx) *(.iplt)

        KEEP (*(.init))
        KEEP (*(.ctors))
        KEEP (*(.dtors))
        KEEP (*(.fini))
    } >FLASH

    .static_thread_data_area : {
        __static_thread_data_list_start = .;
        KEEP(*(.static_thread_data_area SORT_BY_NAME(.__static_thread_data.*)));
        __static_thread_data_list_end = .;
    } >FLASH

    .preinit_array : {
        PROVIDE_HIDDEN (__preinit_array_start = .);
        KEEP (*(.preinit_array*))
        PROVIDE_HIDDEN (__preinit_array_end = .);
    } >FLASH

    .init_array : {
        PROVIDE_HIDDEN (__init_array_start = .);
        KEEP (*(SORT(.init_array.*)))
        KEEP (*(.init_array*))
        PROVIDE_HIDDEN (__init_array_end = .);
    } >FLASH

    .fini_array : {
        PROVIDE_HIDDEN (__fini_array_start = .);
        KEEP (*(SORT(.fini_array.*)))
        KEEP (*(.fini_array*))
        PROVIDE_HIDDEN (__fini_array_end = .);
    } >FLASH

    .rodata : {
        *(.rodata)
        *(.rodata1)
        *(.rodata.*)
        /* Zephyr iterable const objects (._log_const, ...) */
        INPUT_SECTION_FLAGS(!SHF_WRITE) *(._*.static.*)
        /* host libstdc++ objects (native_sim) */
        *(.gcc_except_table .gcc_except_table.*)
    } >FLASH

    .ARM.extab   : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
    .ARM : {
        __exidx_start = .;
        *(.ARM.exidx*)
        __exidx_end = .;
    } >FLASH

    /* Sketches use the loader's TLS block via the definitions in tls-syms.S.
     * ld computes TLS offsets as sym - segment start + aligned TCB size
     * (on ARM/AArch64), or 0 without a TLS segment: anchoring the .tbss at
     * __loader_tls_base (that TCB size, also set in tls-syms.S) makes
     * references to loader TLS symbols land where the loader defined them. */
    .tbss __loader_tls_base : {
        __loader_tls_start = .;
        KEEP(*(.tbss.__loader_tls))
        __loader_tls_end = .;

        /* TLS layout is defined in the loader, sketches can't add new symbols there.
         * Any extra TLS input gets mapped here and is caught by the ASSERT below. */
        *(.tdata .tdata.* .gnu.linkonce.td.*)
        *(.tbss .tbss.* .gnu.linkonce.tb.* .tcommon)
    }
    ASSERT(SIZEOF(.tbss) > 0, "tls-syms.S has no TLS anchor: regenerate the variant's tls-syms.S with extra/gen_provides.py -T")
    ASSERT(SIZEOF(.tbss) == __loader_tls_end - __loader_tls_start, "unsupported TLS in sketch: own __thread variables, or libc functions with TLS not exported by the loader (e.g. asctime, drand48)")

    _sidata = LOADADDR(.data);

    .data : {
        . = ALIGN(4);
        _sdata = .;
        *(.data .data.*)
        /* Zephyr iterable RW objects (._k_*, ._net_buf_pool, ...): entry_point()
           copies only _sdata.._edata, an orphan section would start as garbage */
        INPUT_SECTION_FLAGS(SHF_WRITE) *(._*.static.*)
        *(.igot.plt)
        *(.ramfunc)
        . = ALIGN(4);
        _edata = .;
    } >RAM AT> FLASH

    .bss : {
        . = ALIGN(4);
        _sbss = .;
        *(.bss .bss.* COMMON)
        *(.noinit .noinit.*)
        . = ALIGN(4);
        _ebss = .;
        . = ALIGN(1024);
    } >RAM

    /* not loaded: listed so that --orphan-handling=error only trips on
       sections that the copy in entry_point() would miss; from Zephyr's
       include/zephyr/linker/debug-sections.ld */
    /* following sections are obtained via 'ld --verbose' */
    /* Stabs debugging sections. */
    .stab                  0 : { *(.stab) }
    .stabstr               0 : { *(.stabstr) }
    .stab.excl             0 : { *(.stab.excl) }
    .stab.exclstr          0 : { *(.stab.exclstr) }
    .stab.index            0 : { *(.stab.index) }
    .stab.indexstr         0 : { *(.stab.indexstr) }
    .gnu.build.attributes  0 : { *(.gnu.build.attributes .gnu.build.attributes.*) }
    /* DWARF debug sections: addresses relative to the section start, so at 0 */
    /* DWARF 1 */
    .debug                 0 : { *(.debug) }
    .line                  0 : { *(.line) }
    /* GNU DWARF 1 extensions */
    .debug_srcinfo         0 : { *(.debug_srcinfo) }
    .debug_sfnames         0 : { *(.debug_sfnames) }
    /* DWARF 1.1 and DWARF 2 */
    .debug_aranges         0 : { *(.debug_aranges) }
    .debug_pubnames        0 : { *(.debug_pubnames) }
    /* DWARF 2 */
    .debug_info            0 : { *(.debug_info .gnu.linkonce.wi.*) }
    .debug_abbrev          0 : { *(.debug_abbrev) }
    .debug_line            0 : { *(.debug_line .debug_line.* .debug_line_end ) }
    .debug_frame           0 : { *(.debug_frame) }
    .debug_str             0 : { *(.debug_str) }
    .debug_loc             0 : { *(.debug_loc) }
    .debug_macinfo         0 : { *(.debug_macinfo) }
    /* SGI/MIPS DWARF 2 extensions */
    .debug_weaknames       0 : { *(.debug_weaknames) }
    .debug_funcnames       0 : { *(.debug_funcnames) }
    .debug_typenames       0 : { *(.debug_typenames) }
    .debug_varnames        0 : { *(.debug_varnames) }
    /* DWARF 3 */
    .debug_pubtypes        0 : { *(.debug_pubtypes) }
    .debug_types           0 : { *(.debug_types) }
    .debug_ranges          0 : { *(.debug_ranges) }
    /* DWARF 5 */
    .debug_addr            0 : { *(.debug_addr) }
    .debug_line_str        0 : { *(.debug_line_str) }
    .debug_loclists        0 : { *(.debug_loclists) }
    .debug_macro           0 : { *(.debug_macro) }
    .debug_names           0 : { *(.debug_names) }
    .debug_rnglists        0 : { *(.debug_rnglists) }
    .debug_str_offsets     0 : { *(.debug_str_offsets) }
    .debug_sup             0 : { *(.debug_sup) }

    .symtab : {
        KEEP(*(.symtab))
    }

    .strtab : {
        KEEP(*(.strtab))
    }

    .shstrtab : {
        KEEP(*(.shstrtab))
    }

    .rel : {
        KEEP(*(.rel .rel.*))
    }

    /* RELA relocations (native_sim on x86_64): empty in a static link */
    .rela : {
        *(.rela .rela.*)
    }

    /* link-time constants in a static link: keep them with the code */
    .got : {
        KEEP(*(.got .got.* .got.plt .got.plt*))
    } >FLASH
}
