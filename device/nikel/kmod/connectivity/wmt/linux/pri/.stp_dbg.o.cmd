savedcmd_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/stp_dbg.o := clang -Wp,-MMD,/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/.stp_dbg.o.d -nostdinc -I/home/user/nikel-gki/gki/arch/arm64/include -I./arch/arm64/include/generated -I/home/user/nikel-gki/gki/include -I./include -I/home/user/nikel-gki/gki/arch/arm64/include/uapi -I./arch/arm64/include/generated/uapi -I/home/user/nikel-gki/gki/include/uapi -I./include/generated/uapi -include /home/user/nikel-gki/gki/include/linux/compiler-version.h -include /home/user/nikel-gki/gki/include/linux/kconfig.h -include /home/user/nikel-gki/gki/include/linux/compiler_types.h -D__KERNEL__ --target=aarch64-linux-gnu -fintegrated-as -Werror=unknown-warning-option -Werror=ignored-optimization-argument -Werror=option-ignored -Werror=unused-command-line-argument -mlittle-endian -DKASAN_SHADOW_SCALE_SHIFT= -fmacro-prefix-map=/home/user/nikel-gki/gki/= -Werror -std=gnu11 -fshort-wchar -funsigned-char -fno-common -fno-PIE -fno-strict-aliasing -mgeneral-regs-only -DCONFIG_CC_HAS_K_CONSTRAINT=1 -Wno-psabi -fno-asynchronous-unwind-tables -fno-unwind-tables -mbranch-protection=pac-ret+bti -Wa,-march=armv8.5-a -DARM64_ASM_ARCH='"armv8.5-a"' -DKASAN_SHADOW_SCALE_SHIFT= -fno-delete-null-pointer-checks -Os -fstack-protector-strong -fno-omit-frame-pointer -fno-optimize-sibling-calls -ftrivial-auto-var-init=zero -falign-functions=4 -fstrict-flex-arrays=3 -fno-strict-overflow -fno-stack-check -fno-builtin-wcslen -Wall -Wundef -Werror=implicit-function-declaration -Werror=implicit-int -Werror=return-type -Werror=strict-prototypes -Wno-format-security -Wno-trigraphs -Wno-frame-address -Wno-address-of-packed-member -Wframe-larger-than=2048 -Wno-gnu -Wno-unused-but-set-variable -Wno-unused-const-variable -Wvla -Wno-pointer-sign -Wcast-function-type -Wimplicit-fallthrough -Werror=date-time -Werror=incompatible-pointer-types -Wenum-conversion -Wno-unused-but-set-variable -Wno-unused-const-variable -Wno-pointer-to-enum-cast -Wno-tautological-constant-out-of-range-compare -Wno-unaligned-access -Wno-cast-function-type-strict -Wno-enum-compare-conditional -Wno-missing-field-initializers -Wno-type-limits -Wno-shift-negative-value -Wno-enum-enum-conversion -Wno-initializer-overrides -Wno-sign-compare -mstack-protector-guard=sysreg -mstack-protector-guard-reg=sp_el0 -mstack-protector-guard-offset=1144 -I/home/user/nikel-gki/device/nikel/kmod/connectivity/btif/inc -I/home/user/nikel-gki/device/nikel/kmod/connectivity/btif/plat_inc -I/home/user/nikel-gki/device/nikel/kmod/connectivity/shim -include /home/user/nikel-gki/device/nikel/kmod/connectivity/shim/compat.h -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/include -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/include -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/include -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/include -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/common_detect -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/mt6797/include -Wno-undef -Wno-error  -DMODULE  -DKBUILD_BASENAME='"stp_dbg"' -DKBUILD_MODNAME='"nikel_wmt"' -D__KBUILD_MODNAME=kmod_nikel_wmt -c -o /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/stp_dbg.o /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/stp_dbg.c  

source_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/stp_dbg.o := /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/stp_dbg.c

deps_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/stp_dbg.o := \
    $(wildcard include/config/LOG_STP_INTERNAL) \
  /home/user/nikel-gki/gki/include/linux/compiler-version.h \
    $(wildcard include/config/CC_VERSION_TEXT) \
  /home/user/nikel-gki/gki/include/linux/kconfig.h \
    $(wildcard include/config/CPU_BIG_ENDIAN) \
    $(wildcard include/config/BOOGER) \
    $(wildcard include/config/FOO) \
  /home/user/nikel-gki/gki/include/linux/compiler_types.h \
    $(wildcard include/config/DEBUG_INFO_BTF) \
    $(wildcard include/config/PAHOLE_HAS_BTF_TAG) \
    $(wildcard include/config/FUNCTION_ALIGNMENT) \
    $(wildcard include/config/CC_IS_GCC) \
    $(wildcard include/config/X86_64) \
    $(wildcard include/config/ARM64) \
    $(wildcard include/config/HAVE_ARCH_COMPILER_H) \
    $(wildcard include/config/CC_HAS_COUNTED_BY) \
    $(wildcard include/config/CC_HAS_ASM_INLINE) \
  /home/user/nikel-gki/gki/include/linux/compiler_attributes.h \
  /home/user/nikel-gki/gki/include/linux/compiler-clang.h \
    $(wildcard include/config/ARCH_USE_BUILTIN_BSWAP) \
    $(wildcard include/config/CLANG_VERSION) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/compiler.h \
    $(wildcard include/config/ARM64_PTR_AUTH_KERNEL) \
    $(wildcard include/config/ARM64_PTR_AUTH) \
    $(wildcard include/config/BUILTIN_RETURN_ADDRESS_STRIPS_PAC) \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/shim/compat.h \
  /home/user/nikel-gki/gki/include/linux/kernel.h \
    $(wildcard include/config/PREEMPT_VOLUNTARY_BUILD) \
    $(wildcard include/config/PREEMPT_DYNAMIC) \
    $(wildcard include/config/HAVE_PREEMPT_DYNAMIC_CALL) \
    $(wildcard include/config/HAVE_PREEMPT_DYNAMIC_KEY) \
    $(wildcard include/config/PREEMPT_) \
    $(wildcard include/config/DEBUG_ATOMIC_SLEEP) \
    $(wildcard include/config/SMP) \
    $(wildcard include/config/MMU) \
    $(wildcard include/config/PROVE_LOCKING) \
    $(wildcard include/config/TRACING) \
    $(wildcard include/config/FTRACE_MCOUNT_RECORD) \
  /home/user/nikel-gki/gki/include/linux/stdarg.h \
  /home/user/nikel-gki/gki/include/linux/align.h \
  /home/user/nikel-gki/gki/include/linux/const.h \
  /home/user/nikel-gki/gki/include/vdso/const.h \
  /home/user/nikel-gki/gki/include/uapi/linux/const.h \
  /home/user/nikel-gki/gki/include/linux/array_size.h \
  /home/user/nikel-gki/gki/include/linux/compiler.h \
    $(wildcard include/config/TRACE_BRANCH_PROFILING) \
    $(wildcard include/config/PROFILE_ALL_BRANCHES) \
    $(wildcard include/config/OBJTOOL) \
    $(wildcard include/config/64BIT) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/rwonce.h \
    $(wildcard include/config/LTO) \
    $(wildcard include/config/AS_HAS_LDAPR) \
  /home/user/nikel-gki/gki/include/asm-generic/rwonce.h \
  /home/user/nikel-gki/gki/include/linux/kasan-checks.h \
    $(wildcard include/config/KASAN_GENERIC) \
    $(wildcard include/config/KASAN_SW_TAGS) \
  /home/user/nikel-gki/gki/include/linux/types.h \
    $(wildcard include/config/HAVE_UID16) \
    $(wildcard include/config/UID16) \
    $(wildcard include/config/ARCH_DMA_ADDR_T_64BIT) \
    $(wildcard include/config/PHYS_ADDR_T_64BIT) \
    $(wildcard include/config/ARCH_32BIT_USTAT_F_TINODE) \
  /home/user/nikel-gki/gki/include/uapi/linux/types.h \
  arch/arm64/include/generated/uapi/asm/types.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/types.h \
  /home/user/nikel-gki/gki/include/asm-generic/int-ll64.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/int-ll64.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/bitsperlong.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitsperlong.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/bitsperlong.h \
  /home/user/nikel-gki/gki/include/uapi/linux/posix_types.h \
  /home/user/nikel-gki/gki/include/linux/stddef.h \
  /home/user/nikel-gki/gki/include/uapi/linux/stddef.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/posix_types.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/posix_types.h \
  /home/user/nikel-gki/gki/include/linux/kcsan-checks.h \
    $(wildcard include/config/KCSAN) \
    $(wildcard include/config/KCSAN_WEAK_MEMORY) \
    $(wildcard include/config/KCSAN_IGNORE_ATOMICS) \
  /home/user/nikel-gki/gki/include/linux/limits.h \
  /home/user/nikel-gki/gki/include/uapi/linux/limits.h \
  /home/user/nikel-gki/gki/include/vdso/limits.h \
  /home/user/nikel-gki/gki/include/linux/linkage.h \
    $(wildcard include/config/ARCH_USE_SYM_ANNOTATIONS) \
  /home/user/nikel-gki/gki/include/linux/stringify.h \
  /home/user/nikel-gki/gki/include/linux/export.h \
    $(wildcard include/config/MODVERSIONS) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/linkage.h \
  /home/user/nikel-gki/gki/include/linux/container_of.h \
  /home/user/nikel-gki/gki/include/linux/build_bug.h \
  /home/user/nikel-gki/gki/include/linux/bitops.h \
  /home/user/nikel-gki/gki/include/linux/bits.h \
  /home/user/nikel-gki/gki/include/vdso/bits.h \
  /home/user/nikel-gki/gki/include/linux/overflow.h \
  /home/user/nikel-gki/gki/include/linux/typecheck.h \
  /home/user/nikel-gki/gki/include/uapi/linux/kernel.h \
  /home/user/nikel-gki/gki/include/uapi/linux/sysinfo.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/generic-non-atomic.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/barrier.h \
    $(wildcard include/config/ARM64_PSEUDO_NMI) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/alternative-macros.h \
  arch/arm64/include/generated/asm/cpucaps.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/insn-def.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/brk-imm.h \
  /home/user/nikel-gki/gki/include/asm-generic/barrier.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/bitops.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/builtin-__ffs.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/builtin-ffs.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/builtin-__fls.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/builtin-fls.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/ffz.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/fls64.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/sched.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/hweight.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/arch_hweight.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/const_hweight.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/atomic.h \
  /home/user/nikel-gki/gki/include/linux/atomic.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/atomic.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/cmpxchg.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/lse.h \
    $(wildcard include/config/ARM64_LSE_ATOMICS) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/atomic_ll_sc.h \
    $(wildcard include/config/CC_HAS_K_CONSTRAINT) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/alternative.h \
    $(wildcard include/config/MODULES) \
  /home/user/nikel-gki/gki/include/linux/init.h \
    $(wildcard include/config/MEMORY_HOTPLUG) \
    $(wildcard include/config/HAVE_ARCH_PREL32_RELOCATIONS) \
    $(wildcard include/config/STRICT_KERNEL_RWX) \
    $(wildcard include/config/STRICT_MODULE_RWX) \
    $(wildcard include/config/LTO_CLANG) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/atomic_lse.h \
  /home/user/nikel-gki/gki/include/linux/atomic/atomic-arch-fallback.h \
    $(wildcard include/config/GENERIC_ATOMIC64) \
  /home/user/nikel-gki/gki/include/linux/atomic/atomic-long.h \
  /home/user/nikel-gki/gki/include/linux/atomic/atomic-instrumented.h \
  /home/user/nikel-gki/gki/include/linux/instrumented.h \
  /home/user/nikel-gki/gki/include/linux/kmsan-checks.h \
    $(wildcard include/config/KMSAN) \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/instrumented-atomic.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/lock.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/instrumented-lock.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/non-atomic.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/non-instrumented-non-atomic.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/le.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/byteorder.h \
  /home/user/nikel-gki/gki/include/linux/byteorder/little_endian.h \
  /home/user/nikel-gki/gki/include/uapi/linux/byteorder/little_endian.h \
  /home/user/nikel-gki/gki/include/linux/swab.h \
  /home/user/nikel-gki/gki/include/uapi/linux/swab.h \
  arch/arm64/include/generated/uapi/asm/swab.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/swab.h \
  /home/user/nikel-gki/gki/include/linux/byteorder/generic.h \
  /home/user/nikel-gki/gki/include/asm-generic/bitops/ext2-atomic-setbit.h \
  /home/user/nikel-gki/gki/include/linux/hex.h \
  /home/user/nikel-gki/gki/include/linux/kstrtox.h \
  /home/user/nikel-gki/gki/include/linux/log2.h \
    $(wildcard include/config/ARCH_HAS_ILOG2_U32) \
    $(wildcard include/config/ARCH_HAS_ILOG2_U64) \
  /home/user/nikel-gki/gki/include/linux/math.h \
  arch/arm64/include/generated/asm/div64.h \
  /home/user/nikel-gki/gki/include/asm-generic/div64.h \
  /home/user/nikel-gki/gki/include/linux/minmax.h \
  /home/user/nikel-gki/gki/include/linux/panic.h \
    $(wildcard include/config/PANIC_TIMEOUT) \
  /home/user/nikel-gki/gki/include/linux/printk.h \
    $(wildcard include/config/MESSAGE_LOGLEVEL_DEFAULT) \
    $(wildcard include/config/CONSOLE_LOGLEVEL_DEFAULT) \
    $(wildcard include/config/CONSOLE_LOGLEVEL_QUIET) \
    $(wildcard include/config/EARLY_PRINTK) \
    $(wildcard include/config/PRINTK) \
    $(wildcard include/config/PRINTK_INDEX) \
    $(wildcard include/config/DYNAMIC_DEBUG) \
    $(wildcard include/config/DYNAMIC_DEBUG_CORE) \
  /home/user/nikel-gki/gki/include/linux/kern_levels.h \
  /home/user/nikel-gki/gki/include/linux/ratelimit_types.h \
  /home/user/nikel-gki/gki/include/uapi/linux/param.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/param.h \
  /home/user/nikel-gki/gki/include/asm-generic/param.h \
    $(wildcard include/config/HZ) \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/param.h \
  /home/user/nikel-gki/gki/include/linux/spinlock_types_raw.h \
    $(wildcard include/config/DEBUG_SPINLOCK) \
    $(wildcard include/config/DEBUG_LOCK_ALLOC) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/spinlock_types.h \
  /home/user/nikel-gki/gki/include/asm-generic/qspinlock_types.h \
    $(wildcard include/config/NR_CPUS) \
  /home/user/nikel-gki/gki/include/asm-generic/qrwlock_types.h \
  /home/user/nikel-gki/gki/include/linux/lockdep_types.h \
    $(wildcard include/config/PROVE_RAW_LOCK_NESTING) \
    $(wildcard include/config/LOCKDEP) \
    $(wildcard include/config/LOCK_STAT) \
  /home/user/nikel-gki/gki/include/linux/once_lite.h \
  /home/user/nikel-gki/gki/include/linux/sprintf.h \
  /home/user/nikel-gki/gki/include/linux/static_call_types.h \
    $(wildcard include/config/HAVE_STATIC_CALL) \
    $(wildcard include/config/HAVE_STATIC_CALL_INLINE) \
  /home/user/nikel-gki/gki/include/linux/instruction_pointer.h \
  /home/user/nikel-gki/gki/include/linux/timer.h \
    $(wildcard include/config/DEBUG_OBJECTS_TIMERS) \
    $(wildcard include/config/HOTPLUG_CPU) \
  /home/user/nikel-gki/gki/include/linux/list.h \
    $(wildcard include/config/LIST_HARDENED) \
    $(wildcard include/config/DEBUG_LIST) \
  /home/user/nikel-gki/gki/include/linux/poison.h \
    $(wildcard include/config/ILLEGAL_POINTER_VALUE) \
  /home/user/nikel-gki/gki/include/linux/ktime.h \
  /home/user/nikel-gki/gki/include/linux/time.h \
    $(wildcard include/config/POSIX_TIMERS) \
  /home/user/nikel-gki/gki/include/linux/cache.h \
    $(wildcard include/config/ARCH_HAS_CACHE_LINE_SIZE) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/cache.h \
    $(wildcard include/config/KASAN_HW_TAGS) \
  /home/user/nikel-gki/gki/include/linux/kasan-enabled.h \
    $(wildcard include/config/KASAN) \
  /home/user/nikel-gki/gki/include/linux/static_key.h \
  /home/user/nikel-gki/gki/include/linux/jump_label.h \
    $(wildcard include/config/JUMP_LABEL) \
    $(wildcard include/config/HAVE_ARCH_JUMP_LABEL_RELATIVE) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/jump_label.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/insn.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/cputype.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/sysreg.h \
    $(wildcard include/config/BROKEN_GAS_INST) \
    $(wildcard include/config/ARM64_PA_BITS_52) \
    $(wildcard include/config/ARM64_4K_PAGES) \
    $(wildcard include/config/ARM64_16K_PAGES) \
    $(wildcard include/config/ARM64_64K_PAGES) \
  /home/user/nikel-gki/gki/include/linux/kasan-tags.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/gpr-num.h \
  arch/arm64/include/generated/asm/sysreg-defs.h \
  /home/user/nikel-gki/gki/include/linux/bitfield.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/mte-def.h \
  /home/user/nikel-gki/gki/include/linux/math64.h \
    $(wildcard include/config/ARCH_SUPPORTS_INT128) \
  /home/user/nikel-gki/gki/include/vdso/math64.h \
  /home/user/nikel-gki/gki/include/linux/time64.h \
  /home/user/nikel-gki/gki/include/vdso/time64.h \
  /home/user/nikel-gki/gki/include/uapi/linux/time.h \
  /home/user/nikel-gki/gki/include/uapi/linux/time_types.h \
  /home/user/nikel-gki/gki/include/linux/time32.h \
  /home/user/nikel-gki/gki/include/linux/timex.h \
  /home/user/nikel-gki/gki/include/uapi/linux/timex.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/timex.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/arch_timer.h \
    $(wildcard include/config/ARM_ARCH_TIMER_OOL_WORKAROUND) \
    $(wildcard include/config/COMPAT) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/hwcap.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/hwcap.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/cpufeature.h \
    $(wildcard include/config/ARM64_PAN) \
    $(wildcard include/config/ARM64_SW_TTBR0_PAN) \
    $(wildcard include/config/ARM64_SVE) \
    $(wildcard include/config/ARM64_SME) \
    $(wildcard include/config/ARM64_CNP) \
    $(wildcard include/config/ARM64_MTE) \
    $(wildcard include/config/ARM64_DEBUG_PRIORITY_MASKING) \
    $(wildcard include/config/ARM64_BTI) \
    $(wildcard include/config/ARM64_TLB_RANGE) \
    $(wildcard include/config/ARM64_PA_BITS) \
    $(wildcard include/config/ARM64_HW_AFDBM) \
    $(wildcard include/config/ARM64_AMU_EXTN) \
  /home/user/nikel-gki/gki/include/linux/bug.h \
    $(wildcard include/config/GENERIC_BUG) \
    $(wildcard include/config/BUG_ON_DATA_CORRUPTION) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/bug.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/asm-bug.h \
    $(wildcard include/config/DEBUG_BUGVERBOSE) \
  /home/user/nikel-gki/gki/include/asm-generic/bug.h \
    $(wildcard include/config/BUG) \
    $(wildcard include/config/GENERIC_BUG_RELATIVE_POINTERS) \
  /home/user/nikel-gki/gki/include/linux/instrumentation.h \
    $(wildcard include/config/NOINSTR_VALIDATION) \
  /home/user/nikel-gki/gki/include/linux/smp.h \
    $(wildcard include/config/UP_LATE_INIT) \
    $(wildcard include/config/DEBUG_PREEMPT) \
  /home/user/nikel-gki/gki/include/linux/errno.h \
  /home/user/nikel-gki/gki/include/uapi/linux/errno.h \
  arch/arm64/include/generated/uapi/asm/errno.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/errno.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/errno-base.h \
  /home/user/nikel-gki/gki/include/linux/cpumask.h \
    $(wildcard include/config/FORCE_NR_CPUS) \
    $(wildcard include/config/DEBUG_PER_CPU_MAPS) \
    $(wildcard include/config/CPUMASK_OFFSTACK) \
  /home/user/nikel-gki/gki/include/linux/threads.h \
    $(wildcard include/config/BASE_SMALL) \
  /home/user/nikel-gki/gki/include/linux/bitmap.h \
  /home/user/nikel-gki/gki/include/linux/find.h \
  /home/user/nikel-gki/gki/include/linux/string.h \
    $(wildcard include/config/BINARY_PRINTF) \
    $(wildcard include/config/FORTIFY_SOURCE) \
  /home/user/nikel-gki/gki/include/linux/err.h \
  /home/user/nikel-gki/gki/include/uapi/linux/string.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/string.h \
    $(wildcard include/config/ARCH_HAS_UACCESS_FLUSHCACHE) \
  /home/user/nikel-gki/gki/include/linux/gfp_types.h \
    $(wildcard include/config/CMA) \
  /home/user/nikel-gki/gki/include/linux/numa.h \
    $(wildcard include/config/NODES_SHIFT) \
    $(wildcard include/config/NUMA_KEEP_MEMINFO) \
    $(wildcard include/config/NUMA) \
    $(wildcard include/config/HAVE_ARCH_NODE_DEV_GROUP) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/sparsemem.h \
  /home/user/nikel-gki/gki/include/linux/smp_types.h \
  /home/user/nikel-gki/gki/include/linux/llist.h \
    $(wildcard include/config/ARCH_HAVE_NMI_SAFE_CMPXCHG) \
  /home/user/nikel-gki/gki/include/linux/preempt.h \
    $(wildcard include/config/PREEMPT_RT) \
    $(wildcard include/config/PREEMPT_COUNT) \
    $(wildcard include/config/TRACE_PREEMPT_TOGGLE) \
    $(wildcard include/config/PREEMPTION) \
    $(wildcard include/config/PREEMPT_NOTIFIERS) \
  /home/user/nikel-gki/gki/include/linux/cleanup.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/preempt.h \
  /home/user/nikel-gki/gki/include/linux/thread_info.h \
    $(wildcard include/config/THREAD_INFO_IN_TASK) \
    $(wildcard include/config/GENERIC_ENTRY) \
    $(wildcard include/config/HAVE_ARCH_WITHIN_STACK_FRAMES) \
    $(wildcard include/config/HARDENED_USERCOPY) \
    $(wildcard include/config/SH) \
  /home/user/nikel-gki/gki/include/linux/restart_block.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/current.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/thread_info.h \
    $(wildcard include/config/SHADOW_CALL_STACK) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/memory.h \
    $(wildcard include/config/ARM64_VA_BITS) \
    $(wildcard include/config/KASAN_SHADOW_OFFSET) \
    $(wildcard include/config/VMAP_STACK) \
    $(wildcard include/config/RANDOMIZE_BASE) \
    $(wildcard include/config/DEBUG_VIRTUAL) \
    $(wildcard include/config/EFI) \
    $(wildcard include/config/ARM_GIC_V3_ITS) \
  /home/user/nikel-gki/gki/include/linux/sizes.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/page-def.h \
    $(wildcard include/config/ARM64_PAGE_SHIFT) \
  /home/user/nikel-gki/gki/include/linux/mmdebug.h \
    $(wildcard include/config/DEBUG_VM) \
    $(wildcard include/config/DEBUG_VM_IRQSOFF) \
    $(wildcard include/config/DEBUG_VM_PGFLAGS) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/boot.h \
  /home/user/nikel-gki/gki/include/asm-generic/memory_model.h \
    $(wildcard include/config/FLATMEM) \
    $(wildcard include/config/SPARSEMEM_VMEMMAP) \
    $(wildcard include/config/SPARSEMEM) \
  /home/user/nikel-gki/gki/include/linux/pfn.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/stack_pointer.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/smp.h \
    $(wildcard include/config/ARM64_ACPI_PARKING_PROTOCOL) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/percpu.h \
  /home/user/nikel-gki/gki/include/asm-generic/percpu.h \
    $(wildcard include/config/HAVE_SETUP_PER_CPU_AREA) \
  /home/user/nikel-gki/gki/include/linux/percpu-defs.h \
    $(wildcard include/config/DEBUG_FORCE_WEAK_PER_CPU) \
    $(wildcard include/config/AMD_MEM_ENCRYPT) \
  /home/user/nikel-gki/gki/include/clocksource/arm_arch_timer.h \
    $(wildcard include/config/ARM_ARCH_TIMER) \
  /home/user/nikel-gki/gki/include/linux/timecounter.h \
  /home/user/nikel-gki/gki/include/asm-generic/timex.h \
  /home/user/nikel-gki/gki/include/vdso/time32.h \
  /home/user/nikel-gki/gki/include/vdso/time.h \
  /home/user/nikel-gki/gki/include/linux/jiffies.h \
  /home/user/nikel-gki/gki/include/vdso/jiffies.h \
  include/generated/timeconst.h \
  /home/user/nikel-gki/gki/include/vdso/ktime.h \
  /home/user/nikel-gki/gki/include/linux/timekeeping.h \
    $(wildcard include/config/GENERIC_CMOS_UPDATE) \
  /home/user/nikel-gki/gki/include/linux/clocksource_ids.h \
  /home/user/nikel-gki/gki/include/linux/debugobjects.h \
    $(wildcard include/config/DEBUG_OBJECTS) \
    $(wildcard include/config/DEBUG_OBJECTS_FREE) \
  /home/user/nikel-gki/gki/include/linux/spinlock.h \
  /home/user/nikel-gki/gki/include/linux/irqflags.h \
    $(wildcard include/config/TRACE_IRQFLAGS) \
    $(wildcard include/config/IRQSOFF_TRACER) \
    $(wildcard include/config/PREEMPT_TRACER) \
    $(wildcard include/config/DEBUG_IRQFLAGS) \
    $(wildcard include/config/TRACE_IRQFLAGS_SUPPORT) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/irqflags.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/ptrace.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/ptrace.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/sve_context.h \
  /home/user/nikel-gki/gki/include/linux/bottom_half.h \
  /home/user/nikel-gki/gki/include/linux/lockdep.h \
    $(wildcard include/config/DEBUG_LOCKING_API_SELFTESTS) \
  arch/arm64/include/generated/asm/mmiowb.h \
  /home/user/nikel-gki/gki/include/asm-generic/mmiowb.h \
    $(wildcard include/config/MMIOWB) \
  /home/user/nikel-gki/gki/include/linux/spinlock_types.h \
  /home/user/nikel-gki/gki/include/linux/rwlock_types.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/spinlock.h \
  arch/arm64/include/generated/asm/qspinlock.h \
  /home/user/nikel-gki/gki/include/asm-generic/qspinlock.h \
  arch/arm64/include/generated/asm/qrwlock.h \
  /home/user/nikel-gki/gki/include/asm-generic/qrwlock.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/processor.h \
    $(wildcard include/config/KUSER_HELPERS) \
    $(wildcard include/config/ARM64_FORCE_52BIT) \
    $(wildcard include/config/HAVE_HW_BREAKPOINT) \
    $(wildcard include/config/ARM64_TAGGED_ADDR_ABI) \
  /home/user/nikel-gki/gki/include/linux/android_vendor.h \
    $(wildcard include/config/ANDROID_VENDOR_OEM_DATA) \
  /home/user/nikel-gki/gki/include/vdso/processor.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/vdso/processor.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/hw_breakpoint.h \
    $(wildcard include/config/CPU_PM) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/virt.h \
    $(wildcard include/config/KVM) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/sections.h \
  /home/user/nikel-gki/gki/include/asm-generic/sections.h \
    $(wildcard include/config/HAVE_FUNCTION_DESCRIPTORS) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/kasan.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/mte-kasan.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/pgtable-types.h \
    $(wildcard include/config/PGTABLE_LEVELS) \
  /home/user/nikel-gki/gki/include/asm-generic/pgtable-nopud.h \
  /home/user/nikel-gki/gki/include/asm-generic/pgtable-nop4d.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/pgtable-hwdef.h \
    $(wildcard include/config/ARM64_CONT_PTE_SHIFT) \
    $(wildcard include/config/ARM64_CONT_PMD_SHIFT) \
    $(wildcard include/config/ARM64_VA_BITS_52) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/pointer_auth.h \
  /home/user/nikel-gki/gki/include/uapi/linux/prctl.h \
  /home/user/nikel-gki/gki/include/linux/random.h \
    $(wildcard include/config/VMGENID) \
  /home/user/nikel-gki/gki/include/uapi/linux/random.h \
  /home/user/nikel-gki/gki/include/uapi/linux/ioctl.h \
  arch/arm64/include/generated/uapi/asm/ioctl.h \
  /home/user/nikel-gki/gki/include/asm-generic/ioctl.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/ioctl.h \
  /home/user/nikel-gki/gki/include/linux/irqnr.h \
  /home/user/nikel-gki/gki/include/uapi/linux/irqnr.h \
  /home/user/nikel-gki/gki/include/linux/prandom.h \
  /home/user/nikel-gki/gki/include/linux/once.h \
  /home/user/nikel-gki/gki/include/linux/percpu.h \
    $(wildcard include/config/RANDOM_KMALLOC_CACHES) \
    $(wildcard include/config/NEED_PER_CPU_PAGE_FIRST_CHUNK) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/spectre.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/fpsimd.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/sigcontext.h \
  /home/user/nikel-gki/gki/include/linux/rwlock.h \
    $(wildcard include/config/PREEMPT) \
  /home/user/nikel-gki/gki/include/linux/spinlock_api_smp.h \
    $(wildcard include/config/INLINE_SPIN_LOCK) \
    $(wildcard include/config/INLINE_SPIN_LOCK_BH) \
    $(wildcard include/config/INLINE_SPIN_LOCK_IRQ) \
    $(wildcard include/config/INLINE_SPIN_LOCK_IRQSAVE) \
    $(wildcard include/config/INLINE_SPIN_TRYLOCK) \
    $(wildcard include/config/INLINE_SPIN_TRYLOCK_BH) \
    $(wildcard include/config/UNINLINE_SPIN_UNLOCK) \
    $(wildcard include/config/INLINE_SPIN_UNLOCK_BH) \
    $(wildcard include/config/INLINE_SPIN_UNLOCK_IRQ) \
    $(wildcard include/config/INLINE_SPIN_UNLOCK_IRQRESTORE) \
    $(wildcard include/config/GENERIC_LOCKBREAK) \
  /home/user/nikel-gki/gki/include/linux/rwlock_api_smp.h \
    $(wildcard include/config/INLINE_READ_LOCK) \
    $(wildcard include/config/INLINE_WRITE_LOCK) \
    $(wildcard include/config/INLINE_READ_LOCK_BH) \
    $(wildcard include/config/INLINE_WRITE_LOCK_BH) \
    $(wildcard include/config/INLINE_READ_LOCK_IRQ) \
    $(wildcard include/config/INLINE_WRITE_LOCK_IRQ) \
    $(wildcard include/config/INLINE_READ_LOCK_IRQSAVE) \
    $(wildcard include/config/INLINE_WRITE_LOCK_IRQSAVE) \
    $(wildcard include/config/INLINE_READ_TRYLOCK) \
    $(wildcard include/config/INLINE_WRITE_TRYLOCK) \
    $(wildcard include/config/INLINE_READ_UNLOCK) \
    $(wildcard include/config/INLINE_WRITE_UNLOCK) \
    $(wildcard include/config/INLINE_READ_UNLOCK_BH) \
    $(wildcard include/config/INLINE_WRITE_UNLOCK_BH) \
    $(wildcard include/config/INLINE_READ_UNLOCK_IRQ) \
    $(wildcard include/config/INLINE_WRITE_UNLOCK_IRQ) \
    $(wildcard include/config/INLINE_READ_UNLOCK_IRQRESTORE) \
    $(wildcard include/config/INLINE_WRITE_UNLOCK_IRQRESTORE) \
  /home/user/nikel-gki/gki/include/linux/android_kabi.h \
    $(wildcard include/config/ANDROID_KABI_RESERVE) \
  /home/user/nikel-gki/gki/include/linux/delay.h \
  /home/user/nikel-gki/gki/include/linux/sched.h \
    $(wildcard include/config/VIRT_CPU_ACCOUNTING_NATIVE) \
    $(wildcard include/config/SCHED_INFO) \
    $(wildcard include/config/SCHEDSTATS) \
    $(wildcard include/config/SCHED_CORE) \
    $(wildcard include/config/FAIR_GROUP_SCHED) \
    $(wildcard include/config/RT_GROUP_SCHED) \
    $(wildcard include/config/RT_MUTEXES) \
    $(wildcard include/config/UCLAMP_TASK) \
    $(wildcard include/config/UCLAMP_BUCKETS_COUNT) \
    $(wildcard include/config/KMAP_LOCAL) \
    $(wildcard include/config/CGROUP_SCHED) \
    $(wildcard include/config/BLK_DEV_IO_TRACE) \
    $(wildcard include/config/PREEMPT_RCU) \
    $(wildcard include/config/TASKS_RCU) \
    $(wildcard include/config/TASKS_TRACE_RCU) \
    $(wildcard include/config/MEMCG) \
    $(wildcard include/config/LRU_GEN) \
    $(wildcard include/config/COMPAT_BRK) \
    $(wildcard include/config/CGROUPS) \
    $(wildcard include/config/BLK_CGROUP) \
    $(wildcard include/config/PSI) \
    $(wildcard include/config/PAGE_OWNER) \
    $(wildcard include/config/EVENTFD) \
    $(wildcard include/config/IOMMU_SVA) \
    $(wildcard include/config/CPU_SUP_INTEL) \
    $(wildcard include/config/TASK_DELAY_ACCT) \
    $(wildcard include/config/STACKPROTECTOR) \
    $(wildcard include/config/ARCH_HAS_SCALED_CPUTIME) \
    $(wildcard include/config/CPU_FREQ_TIMES) \
    $(wildcard include/config/VIRT_CPU_ACCOUNTING_GEN) \
    $(wildcard include/config/NO_HZ_FULL) \
    $(wildcard include/config/POSIX_CPUTIMERS) \
    $(wildcard include/config/POSIX_CPU_TIMERS_TASK_WORK) \
    $(wildcard include/config/KEYS) \
    $(wildcard include/config/SYSVIPC) \
    $(wildcard include/config/DETECT_HUNG_TASK) \
    $(wildcard include/config/IO_URING) \
    $(wildcard include/config/AUDIT) \
    $(wildcard include/config/AUDITSYSCALL) \
    $(wildcard include/config/DEBUG_MUTEXES) \
    $(wildcard include/config/UBSAN) \
    $(wildcard include/config/UBSAN_TRAP) \
    $(wildcard include/config/COMPACTION) \
    $(wildcard include/config/TASK_XACCT) \
    $(wildcard include/config/CPUSETS) \
    $(wildcard include/config/X86_CPU_RESCTRL) \
    $(wildcard include/config/FUTEX) \
    $(wildcard include/config/PERF_EVENTS) \
    $(wildcard include/config/NUMA_BALANCING) \
    $(wildcard include/config/RSEQ) \
    $(wildcard include/config/SCHED_MM_CID) \
    $(wildcard include/config/FAULT_INJECTION) \
    $(wildcard include/config/LATENCYTOP) \
    $(wildcard include/config/KUNIT) \
    $(wildcard include/config/FUNCTION_GRAPH_TRACER) \
    $(wildcard include/config/KCOV) \
    $(wildcard include/config/UPROBES) \
    $(wildcard include/config/BCACHE) \
    $(wildcard include/config/LIVEPATCH) \
    $(wildcard include/config/SECURITY) \
    $(wildcard include/config/BPF_SYSCALL) \
    $(wildcard include/config/GCC_PLUGIN_STACKLEAK) \
    $(wildcard include/config/X86_MCE) \
    $(wildcard include/config/KRETPROBES) \
    $(wildcard include/config/RETHOOK) \
    $(wildcard include/config/ARCH_HAS_PARANOID_L1D_FLUSH) \
    $(wildcard include/config/RV) \
    $(wildcard include/config/USER_EVENTS) \
    $(wildcard include/config/ARCH_TASK_STRUCT_ON_STACK) \
    $(wildcard include/config/PREEMPT_NONE) \
    $(wildcard include/config/PREEMPT_VOLUNTARY) \
    $(wildcard include/config/MEMBARRIER) \
    $(wildcard include/config/DEBUG_RSEQ) \
  /home/user/nikel-gki/gki/include/uapi/linux/sched.h \
  /home/user/nikel-gki/gki/include/linux/pid.h \
  /home/user/nikel-gki/gki/include/linux/rculist.h \
    $(wildcard include/config/PROVE_RCU_LIST) \
  /home/user/nikel-gki/gki/include/linux/rcupdate.h \
    $(wildcard include/config/TINY_RCU) \
    $(wildcard include/config/RCU_STRICT_GRACE_PERIOD) \
    $(wildcard include/config/RCU_LAZY) \
    $(wildcard include/config/TASKS_RCU_GENERIC) \
    $(wildcard include/config/RCU_STALL_COMMON) \
    $(wildcard include/config/KVM_XFER_TO_GUEST_WORK) \
    $(wildcard include/config/RCU_NOCB_CPU) \
    $(wildcard include/config/TASKS_RUDE_RCU) \
    $(wildcard include/config/TREE_RCU) \
    $(wildcard include/config/DEBUG_OBJECTS_RCU_HEAD) \
    $(wildcard include/config/PROVE_RCU) \
    $(wildcard include/config/ARCH_WEAK_RELEASE_ACQUIRE) \
  /home/user/nikel-gki/gki/include/linux/context_tracking_irq.h \
    $(wildcard include/config/CONTEXT_TRACKING_IDLE) \
  /home/user/nikel-gki/gki/include/linux/rcutree.h \
  /home/user/nikel-gki/gki/include/linux/wait.h \
  /home/user/nikel-gki/gki/include/uapi/linux/wait.h \
  /home/user/nikel-gki/gki/include/linux/refcount.h \
  /home/user/nikel-gki/gki/include/linux/sem.h \
  /home/user/nikel-gki/gki/include/uapi/linux/sem.h \
  /home/user/nikel-gki/gki/include/linux/ipc.h \
  /home/user/nikel-gki/gki/include/linux/uidgid.h \
    $(wildcard include/config/MULTIUSER) \
    $(wildcard include/config/USER_NS) \
  /home/user/nikel-gki/gki/include/linux/highuid.h \
  /home/user/nikel-gki/gki/include/linux/rhashtable-types.h \
  /home/user/nikel-gki/gki/include/linux/mutex.h \
    $(wildcard include/config/MUTEX_SPIN_ON_OWNER) \
  /home/user/nikel-gki/gki/include/linux/osq_lock.h \
  /home/user/nikel-gki/gki/include/linux/debug_locks.h \
  /home/user/nikel-gki/gki/include/linux/workqueue.h \
    $(wildcard include/config/DEBUG_OBJECTS_WORK) \
    $(wildcard include/config/FREEZER) \
    $(wildcard include/config/SYSFS) \
    $(wildcard include/config/WQ_WATCHDOG) \
  /home/user/nikel-gki/gki/include/uapi/linux/ipc.h \
  arch/arm64/include/generated/uapi/asm/ipcbuf.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/ipcbuf.h \
  arch/arm64/include/generated/uapi/asm/sembuf.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/sembuf.h \
  /home/user/nikel-gki/gki/include/linux/shm.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/page.h \
  /home/user/nikel-gki/gki/include/linux/personality.h \
  /home/user/nikel-gki/gki/include/uapi/linux/personality.h \
  /home/user/nikel-gki/gki/include/asm-generic/getorder.h \
  /home/user/nikel-gki/gki/include/uapi/linux/shm.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/hugetlb_encode.h \
  arch/arm64/include/generated/uapi/asm/shmbuf.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/shmbuf.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/shmparam.h \
  /home/user/nikel-gki/gki/include/asm-generic/shmparam.h \
  /home/user/nikel-gki/gki/include/linux/kmsan_types.h \
  /home/user/nikel-gki/gki/include/linux/plist.h \
    $(wildcard include/config/DEBUG_PLIST) \
  /home/user/nikel-gki/gki/include/linux/hrtimer.h \
    $(wildcard include/config/HIGH_RES_TIMERS) \
    $(wildcard include/config/TIME_LOW_RES) \
    $(wildcard include/config/TIMERFD) \
  /home/user/nikel-gki/gki/include/linux/hrtimer_defs.h \
  /home/user/nikel-gki/gki/include/linux/rbtree.h \
  /home/user/nikel-gki/gki/include/linux/rbtree_types.h \
  /home/user/nikel-gki/gki/include/linux/seqlock.h \
  /home/user/nikel-gki/gki/include/linux/timerqueue.h \
  /home/user/nikel-gki/gki/include/linux/seccomp.h \
    $(wildcard include/config/SECCOMP) \
    $(wildcard include/config/HAVE_ARCH_SECCOMP_FILTER) \
    $(wildcard include/config/SECCOMP_FILTER) \
    $(wildcard include/config/CHECKPOINT_RESTORE) \
    $(wildcard include/config/SECCOMP_CACHE_DEBUG) \
  /home/user/nikel-gki/gki/include/uapi/linux/seccomp.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/seccomp.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/unistd.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/unistd.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/unistd.h \
  /home/user/nikel-gki/gki/include/asm-generic/seccomp.h \
  /home/user/nikel-gki/gki/include/uapi/linux/unistd.h \
  /home/user/nikel-gki/gki/include/linux/nodemask.h \
    $(wildcard include/config/HIGHMEM) \
  /home/user/nikel-gki/gki/include/linux/resource.h \
  /home/user/nikel-gki/gki/include/uapi/linux/resource.h \
  arch/arm64/include/generated/uapi/asm/resource.h \
  /home/user/nikel-gki/gki/include/asm-generic/resource.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/resource.h \
  /home/user/nikel-gki/gki/include/linux/latencytop.h \
  /home/user/nikel-gki/gki/include/linux/sched/prio.h \
  /home/user/nikel-gki/gki/include/linux/sched/types.h \
  /home/user/nikel-gki/gki/include/linux/signal_types.h \
    $(wildcard include/config/OLD_SIGACTION) \
  /home/user/nikel-gki/gki/include/uapi/linux/signal.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/signal.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/signal.h \
  /home/user/nikel-gki/gki/include/asm-generic/signal.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/signal.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/signal-defs.h \
  arch/arm64/include/generated/uapi/asm/siginfo.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/siginfo.h \
  /home/user/nikel-gki/gki/include/linux/syscall_user_dispatch.h \
  /home/user/nikel-gki/gki/include/linux/mm_types_task.h \
    $(wildcard include/config/ARCH_WANT_BATCHED_UNMAP_TLB_FLUSH) \
    $(wildcard include/config/SPLIT_PTLOCK_CPUS) \
    $(wildcard include/config/ARCH_ENABLE_SPLIT_PMD_PTLOCK) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/tlbbatch.h \
  /home/user/nikel-gki/gki/include/linux/task_io_accounting.h \
    $(wildcard include/config/TASK_IO_ACCOUNTING) \
  /home/user/nikel-gki/gki/include/linux/posix-timers.h \
  /home/user/nikel-gki/gki/include/linux/alarmtimer.h \
    $(wildcard include/config/RTC_CLASS) \
  /home/user/nikel-gki/gki/include/uapi/linux/rseq.h \
  /home/user/nikel-gki/gki/include/linux/kcsan.h \
  /home/user/nikel-gki/gki/include/linux/rv.h \
    $(wildcard include/config/RV_REACTORS) \
  /home/user/nikel-gki/gki/include/linux/livepatch_sched.h \
  arch/arm64/include/generated/asm/kmap_size.h \
  /home/user/nikel-gki/gki/include/asm-generic/kmap_size.h \
    $(wildcard include/config/DEBUG_KMAP_LOCAL) \
  arch/arm64/include/generated/asm/delay.h \
  /home/user/nikel-gki/gki/include/asm-generic/delay.h \
  /home/user/nikel-gki/gki/include/linux/slab.h \
    $(wildcard include/config/DEBUG_SLAB) \
    $(wildcard include/config/SLUB_TINY) \
    $(wildcard include/config/FAILSLAB) \
    $(wildcard include/config/MEMCG_KMEM) \
    $(wildcard include/config/KFENCE) \
    $(wildcard include/config/SLAB) \
    $(wildcard include/config/SLUB) \
    $(wildcard include/config/ZONE_DMA) \
  /home/user/nikel-gki/gki/include/linux/gfp.h \
    $(wildcard include/config/ZONE_DMA32) \
    $(wildcard include/config/ZONE_DEVICE) \
    $(wildcard include/config/CONTIG_ALLOC) \
  /home/user/nikel-gki/gki/include/linux/mmzone.h \
    $(wildcard include/config/ARCH_FORCE_MAX_ORDER) \
    $(wildcard include/config/PAGE_BLOCK_ORDER) \
    $(wildcard include/config/MEMORY_ISOLATION) \
    $(wildcard include/config/UNACCEPTED_MEMORY) \
    $(wildcard include/config/SWAP) \
    $(wildcard include/config/TRANSPARENT_HUGEPAGE) \
    $(wildcard include/config/LRU_GEN_STATS) \
    $(wildcard include/config/MEMORY_FAILURE) \
    $(wildcard include/config/PAGE_EXTENSION) \
    $(wildcard include/config/DEFERRED_STRUCT_PAGE_INIT) \
    $(wildcard include/config/HAVE_MEMORYLESS_NODES) \
    $(wildcard include/config/SPARSEMEM_EXTREME) \
    $(wildcard include/config/HAVE_ARCH_PFN_VALID) \
  /home/user/nikel-gki/gki/include/linux/list_nulls.h \
  /home/user/nikel-gki/gki/include/linux/pageblock-flags.h \
    $(wildcard include/config/HUGETLB_PAGE) \
    $(wildcard include/config/HUGETLB_PAGE_SIZE_VARIABLE) \
  /home/user/nikel-gki/gki/include/linux/page-flags-layout.h \
  include/generated/bounds.h \
  /home/user/nikel-gki/gki/include/linux/mm_types.h \
    $(wildcard include/config/HAVE_ALIGNED_STRUCT_PAGE) \
    $(wildcard include/config/HUGETLB_PMD_PAGE_TABLE_SHARING) \
    $(wildcard include/config/USERFAULTFD) \
    $(wildcard include/config/PER_VMA_LOCK) \
    $(wildcard include/config/ANON_VMA_NAME) \
    $(wildcard include/config/HAVE_ARCH_COMPAT_MMAP_BASES) \
    $(wildcard include/config/AIO) \
    $(wildcard include/config/MMU_NOTIFIER) \
    $(wildcard include/config/KSM) \
  /home/user/nikel-gki/gki/include/linux/auxvec.h \
  /home/user/nikel-gki/gki/include/uapi/linux/auxvec.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/auxvec.h \
  /home/user/nikel-gki/gki/include/linux/kref.h \
  /home/user/nikel-gki/gki/include/linux/maple_tree.h \
    $(wildcard include/config/MAPLE_RCU_DISABLED) \
    $(wildcard include/config/DEBUG_MAPLE_TREE) \
  /home/user/nikel-gki/gki/include/linux/rwsem.h \
    $(wildcard include/config/RWSEM_SPIN_ON_OWNER) \
    $(wildcard include/config/DEBUG_RWSEMS) \
  /home/user/nikel-gki/gki/include/linux/completion.h \
  /home/user/nikel-gki/gki/include/linux/swait.h \
  /home/user/nikel-gki/gki/include/linux/uprobes.h \
  /home/user/nikel-gki/gki/include/linux/percpu_counter.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/mmu.h \
  /home/user/nikel-gki/gki/include/linux/page-flags.h \
    $(wildcard include/config/ARCH_USES_PG_UNCACHED) \
    $(wildcard include/config/PAGE_IDLE_FLAG) \
    $(wildcard include/config/ARCH_USES_PG_ARCH_X) \
    $(wildcard include/config/HUGETLB_PAGE_OPTIMIZE_VMEMMAP) \
    $(wildcard include/config/DEBUG_KMAP_LOCAL_FORCE_MAP) \
  /home/user/nikel-gki/gki/include/linux/local_lock.h \
  /home/user/nikel-gki/gki/include/linux/local_lock_internal.h \
  /home/user/nikel-gki/gki/include/linux/memory_hotplug.h \
    $(wildcard include/config/HAVE_ARCH_NODEDATA_EXTENSION) \
    $(wildcard include/config/ARCH_HAS_ADD_PAGES) \
    $(wildcard include/config/MEMORY_HOTREMOVE) \
  /home/user/nikel-gki/gki/include/linux/notifier.h \
    $(wildcard include/config/TREE_SRCU) \
  /home/user/nikel-gki/gki/include/linux/srcu.h \
    $(wildcard include/config/TINY_SRCU) \
    $(wildcard include/config/NEED_SRCU_NMI_SAFE) \
  /home/user/nikel-gki/gki/include/linux/rcu_segcblist.h \
  /home/user/nikel-gki/gki/include/linux/srcutree.h \
  /home/user/nikel-gki/gki/include/linux/rcu_node_tree.h \
    $(wildcard include/config/RCU_FANOUT) \
    $(wildcard include/config/RCU_FANOUT_LEAF) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/mmzone.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/numa.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/topology.h \
    $(wildcard include/config/ACPI_CPPC_LIB) \
  /home/user/nikel-gki/gki/include/linux/arch_topology.h \
    $(wildcard include/config/GENERIC_ARCH_TOPOLOGY) \
  /home/user/nikel-gki/gki/include/asm-generic/topology.h \
  /home/user/nikel-gki/gki/include/asm-generic/numa.h \
  /home/user/nikel-gki/gki/include/linux/topology.h \
    $(wildcard include/config/USE_PERCPU_NUMA_NODE_ID) \
    $(wildcard include/config/SCHED_SMT) \
  /home/user/nikel-gki/gki/include/linux/percpu-refcount.h \
  /home/user/nikel-gki/gki/include/linux/hash.h \
    $(wildcard include/config/HAVE_ARCH_HASH) \
  /home/user/nikel-gki/gki/include/linux/kasan.h \
    $(wildcard include/config/KASAN_STACK) \
    $(wildcard include/config/KASAN_VMALLOC) \
  /home/user/nikel-gki/gki/include/linux/vmalloc.h \
    $(wildcard include/config/HAVE_ARCH_HUGE_VMALLOC) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/vmalloc.h \
    $(wildcard include/config/HAVE_ARCH_HUGE_VMAP) \
    $(wildcard include/config/PTDUMP_DEBUGFS) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/pgtable.h \
    $(wildcard include/config/PAGE_TABLE_CHECK) \
    $(wildcard include/config/ARCH_ENABLE_THP_MIGRATION) \
    $(wildcard include/config/ARM64_CONTPTE) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/proc-fns.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/mte.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/pgtable-prot.h \
    $(wildcard include/config/ARM64_BTI_KERNEL) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/tlbflush.h \
  /home/user/nikel-gki/gki/include/linux/mmu_notifier.h \
  /home/user/nikel-gki/gki/include/linux/mmap_lock.h \
  /home/user/nikel-gki/gki/include/linux/tracepoint-defs.h \
    $(wildcard include/config/TRACEPOINTS) \
  /home/user/nikel-gki/gki/include/linux/interval_tree.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/fixmap.h \
    $(wildcard include/config/ACPI_APEI_GHES) \
    $(wildcard include/config/ARM_SDE_INTERFACE) \
    $(wildcard include/config/UNMAP_KERNEL_AT_EL0) \
    $(wildcard include/config/RELOCATABLE) \
  /home/user/nikel-gki/gki/include/asm-generic/fixmap.h \
  /home/user/nikel-gki/gki/include/linux/page_table_check.h \
  /home/user/nikel-gki/gki/include/net/sock.h \
    $(wildcard include/config/IPV6) \
    $(wildcard include/config/SOCK_RX_QUEUE_MAPPING) \
    $(wildcard include/config/NET_RX_BUSY_POLL) \
    $(wildcard include/config/XFRM) \
    $(wildcard include/config/SOCK_VALIDATE_XMIT) \
    $(wildcard include/config/NET) \
    $(wildcard include/config/RPS) \
    $(wildcard include/config/PROC_FS) \
    $(wildcard include/config/MPTCP) \
    $(wildcard include/config/SOCK_CGROUP_DATA) \
    $(wildcard include/config/INET) \
    $(wildcard include/config/TLS_DEVICE) \
  /home/user/nikel-gki/gki/include/linux/hardirq.h \
  /home/user/nikel-gki/gki/include/linux/context_tracking_state.h \
    $(wildcard include/config/CONTEXT_TRACKING_USER) \
    $(wildcard include/config/CONTEXT_TRACKING) \
  /home/user/nikel-gki/gki/include/linux/ftrace_irq.h \
    $(wildcard include/config/HWLAT_TRACER) \
    $(wildcard include/config/OSNOISE_TRACER) \
  /home/user/nikel-gki/gki/include/linux/vtime.h \
    $(wildcard include/config/VIRT_CPU_ACCOUNTING) \
    $(wildcard include/config/IRQ_TIME_ACCOUNTING) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/hardirq.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/irq.h \
  /home/user/nikel-gki/gki/include/asm-generic/irq.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/kvm_arm.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/esr.h \
  /home/user/nikel-gki/gki/include/asm-generic/hardirq.h \
  /home/user/nikel-gki/gki/include/linux/irq.h \
    $(wildcard include/config/GENERIC_IRQ_EFFECTIVE_AFF_MASK) \
    $(wildcard include/config/GENERIC_IRQ_IPI) \
    $(wildcard include/config/IRQ_DOMAIN_HIERARCHY) \
    $(wildcard include/config/DEPRECATED_IRQ_CPU_ONOFFLINE) \
    $(wildcard include/config/GENERIC_IRQ_MIGRATION) \
    $(wildcard include/config/GENERIC_PENDING_IRQ) \
    $(wildcard include/config/HARDIRQS_SW_RESEND) \
    $(wildcard include/config/GENERIC_IRQ_LEGACY) \
    $(wildcard include/config/GENERIC_IRQ_MULTI_HANDLER) \
  /home/user/nikel-gki/gki/include/linux/irqhandler.h \
  /home/user/nikel-gki/gki/include/linux/irqreturn.h \
  /home/user/nikel-gki/gki/include/linux/io.h \
    $(wildcard include/config/HAS_IOPORT_MAP) \
    $(wildcard include/config/PCI) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/io.h \
  /home/user/nikel-gki/gki/include/linux/pgtable.h \
    $(wildcard include/config/HIGHPTE) \
    $(wildcard include/config/ARCH_HAS_NONLEAF_PMD_YOUNG) \
    $(wildcard include/config/GUP_GET_PXX_LOW_HIGH) \
    $(wildcard include/config/ARCH_WANT_PMD_MKWRITE) \
    $(wildcard include/config/HAVE_ARCH_TRANSPARENT_HUGEPAGE_PUD) \
    $(wildcard include/config/HAVE_ARCH_SOFT_DIRTY) \
    $(wildcard include/config/ARCH_HAS_PTE_DEVMAP) \
    $(wildcard include/config/X86_ESPFIX64) \
  /home/user/nikel-gki/gki/include/asm-generic/pgtable_uffd.h \
    $(wildcard include/config/HAVE_ARCH_USERFAULTFD_WP) \
  arch/arm64/include/generated/asm/early_ioremap.h \
  /home/user/nikel-gki/gki/include/asm-generic/early_ioremap.h \
    $(wildcard include/config/GENERIC_EARLY_IOREMAP) \
  /home/user/nikel-gki/gki/include/asm-generic/io.h \
    $(wildcard include/config/GENERIC_IOMAP) \
    $(wildcard include/config/TRACE_MMIO_ACCESS) \
    $(wildcard include/config/GENERIC_IOREMAP) \
  /home/user/nikel-gki/gki/include/asm-generic/pci_iomap.h \
    $(wildcard include/config/NO_GENERIC_PCI_IOPORT_MAP) \
    $(wildcard include/config/GENERIC_PCI_IOMAP) \
  /home/user/nikel-gki/gki/include/linux/logic_pio.h \
    $(wildcard include/config/INDIRECT_PIO) \
  /home/user/nikel-gki/gki/include/linux/fwnode.h \
  arch/arm64/include/generated/asm/irq_regs.h \
  /home/user/nikel-gki/gki/include/asm-generic/irq_regs.h \
  /home/user/nikel-gki/gki/include/linux/irqdesc.h \
    $(wildcard include/config/PM_SLEEP) \
    $(wildcard include/config/GENERIC_IRQ_DEBUGFS) \
    $(wildcard include/config/SPARSE_IRQ) \
    $(wildcard include/config/IRQ_DOMAIN) \
  /home/user/nikel-gki/gki/include/linux/kobject.h \
    $(wildcard include/config/UEVENT_HELPER) \
    $(wildcard include/config/DEBUG_KOBJECT_RELEASE) \
  /home/user/nikel-gki/gki/include/linux/sysfs.h \
  /home/user/nikel-gki/gki/include/linux/kernfs.h \
    $(wildcard include/config/KERNFS) \
  /home/user/nikel-gki/gki/include/linux/idr.h \
  /home/user/nikel-gki/gki/include/linux/radix-tree.h \
  /home/user/nikel-gki/gki/include/linux/xarray.h \
    $(wildcard include/config/XARRAY_MULTI) \
  /home/user/nikel-gki/gki/include/linux/sched/mm.h \
    $(wildcard include/config/MMU_LAZY_TLB_REFCOUNT) \
    $(wildcard include/config/ARCH_HAS_MEMBARRIER_CALLBACKS) \
  /home/user/nikel-gki/gki/include/linux/sync_core.h \
    $(wildcard include/config/ARCH_HAS_SYNC_CORE_BEFORE_USERMODE) \
  /home/user/nikel-gki/gki/include/linux/kobject_ns.h \
  /home/user/nikel-gki/gki/include/linux/stat.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/stat.h \
  arch/arm64/include/generated/uapi/asm/stat.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/stat.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/compat.h \
  /home/user/nikel-gki/gki/include/asm-generic/compat.h \
    $(wildcard include/config/COMPAT_FOR_U64_ALIGNMENT) \
  /home/user/nikel-gki/gki/include/linux/sched/task_stack.h \
    $(wildcard include/config/STACK_GROWSUP) \
    $(wildcard include/config/DEBUG_STACK_USAGE) \
  /home/user/nikel-gki/gki/include/uapi/linux/magic.h \
  /home/user/nikel-gki/gki/include/uapi/linux/stat.h \
  arch/arm64/include/generated/asm/hw_irq.h \
  /home/user/nikel-gki/gki/include/asm-generic/hw_irq.h \
  /home/user/nikel-gki/gki/include/linux/netdevice.h \
    $(wildcard include/config/DCB) \
    $(wildcard include/config/HYPERV_NET) \
    $(wildcard include/config/WLAN) \
    $(wildcard include/config/AX25) \
    $(wildcard include/config/MAC80211_MESH) \
    $(wildcard include/config/NET_IPIP) \
    $(wildcard include/config/NET_IPGRE) \
    $(wildcard include/config/IPV6_SIT) \
    $(wildcard include/config/IPV6_TUNNEL) \
    $(wildcard include/config/NETPOLL) \
    $(wildcard include/config/XPS) \
    $(wildcard include/config/XDP_SOCKETS) \
    $(wildcard include/config/BQL) \
    $(wildcard include/config/SYSCTL) \
    $(wildcard include/config/RFS_ACCEL) \
    $(wildcard include/config/FCOE) \
    $(wildcard include/config/XFRM_OFFLOAD) \
    $(wildcard include/config/NET_POLL_CONTROLLER) \
    $(wildcard include/config/LIBFCOE) \
    $(wildcard include/config/NET_L3_MASTER_DEV) \
    $(wildcard include/config/VLAN_8021Q) \
    $(wildcard include/config/NET_DSA) \
    $(wildcard include/config/TIPC) \
    $(wildcard include/config/ATALK) \
    $(wildcard include/config/IEEE802154) \
    $(wildcard include/config/6LOWPAN) \
    $(wildcard include/config/MPLS_ROUTING) \
    $(wildcard include/config/MCTP) \
    $(wildcard include/config/NET_XGRESS) \
    $(wildcard include/config/NETFILTER_INGRESS) \
    $(wildcard include/config/NETFILTER_EGRESS) \
    $(wildcard include/config/NET_SCHED) \
    $(wildcard include/config/PCPU_DEV_REFCNT) \
    $(wildcard include/config/GARP) \
    $(wildcard include/config/MRP) \
    $(wildcard include/config/NET_DROP_MONITOR) \
    $(wildcard include/config/CGROUP_NET_PRIO) \
    $(wildcard include/config/MACSEC) \
    $(wildcard include/config/NET_FLOW_LIMIT) \
    $(wildcard include/config/NET_EGRESS) \
    $(wildcard include/config/NET_DEV_REFCNT_TRACKER) \
    $(wildcard include/config/ETHTOOL_NETLINK) \
  /home/user/nikel-gki/gki/include/linux/prefetch.h \
  arch/arm64/include/generated/asm/local.h \
  /home/user/nikel-gki/gki/include/asm-generic/local.h \
  /home/user/nikel-gki/gki/include/linux/dynamic_queue_limits.h \
  /home/user/nikel-gki/gki/include/net/net_namespace.h \
    $(wildcard include/config/NF_CONNTRACK) \
    $(wildcard include/config/NF_FLOW_TABLE) \
    $(wildcard include/config/UNIX) \
    $(wildcard include/config/IEEE802154_6LOWPAN) \
    $(wildcard include/config/IP_SCTP) \
    $(wildcard include/config/NETFILTER) \
    $(wildcard include/config/NF_TABLES) \
    $(wildcard include/config/WEXT_CORE) \
    $(wildcard include/config/IP_VS) \
    $(wildcard include/config/MPLS) \
    $(wildcard include/config/CAN) \
    $(wildcard include/config/CRYPTO_USER) \
    $(wildcard include/config/SMC) \
    $(wildcard include/config/NET_NS) \
    $(wildcard include/config/NET_NS_REFCNT_TRACKER) \
  /home/user/nikel-gki/gki/include/linux/sysctl.h \
  /home/user/nikel-gki/gki/include/uapi/linux/sysctl.h \
  /home/user/nikel-gki/gki/include/net/flow.h \
  /home/user/nikel-gki/gki/include/linux/in6.h \
  /home/user/nikel-gki/gki/include/uapi/linux/in6.h \
  /home/user/nikel-gki/gki/include/uapi/linux/libc-compat.h \
  /home/user/nikel-gki/gki/include/net/netns/core.h \
  /home/user/nikel-gki/gki/include/net/netns/mib.h \
    $(wildcard include/config/XFRM_STATISTICS) \
    $(wildcard include/config/TLS) \
    $(wildcard include/config/TLS_STATS) \
  /home/user/nikel-gki/gki/include/net/snmp.h \
  /home/user/nikel-gki/gki/include/uapi/linux/snmp.h \
  /home/user/nikel-gki/gki/include/linux/u64_stats_sync.h \
  arch/arm64/include/generated/asm/local64.h \
  /home/user/nikel-gki/gki/include/asm-generic/local64.h \
  /home/user/nikel-gki/gki/include/net/netns/unix.h \
  /home/user/nikel-gki/gki/include/net/netns/packet.h \
  /home/user/nikel-gki/gki/include/net/netns/ipv4.h \
    $(wildcard include/config/IP_MULTIPLE_TABLES) \
    $(wildcard include/config/IP_ROUTE_CLASSID) \
    $(wildcard include/config/IP_MROUTE) \
    $(wildcard include/config/IP_MROUTE_MULTIPLE_TABLES) \
    $(wildcard include/config/IP_ROUTE_MULTIPATH) \
  /home/user/nikel-gki/gki/include/net/inet_frag.h \
  /home/user/nikel-gki/gki/include/net/dropreason-core.h \
  /home/user/nikel-gki/gki/include/linux/siphash.h \
    $(wildcard include/config/HAVE_EFFICIENT_UNALIGNED_ACCESS) \
  /home/user/nikel-gki/gki/include/net/netns/ipv6.h \
    $(wildcard include/config/IPV6_MULTIPLE_TABLES) \
    $(wildcard include/config/IPV6_SUBTREES) \
    $(wildcard include/config/IPV6_MROUTE) \
    $(wildcard include/config/IPV6_MROUTE_MULTIPLE_TABLES) \
    $(wildcard include/config/NF_DEFRAG_IPV6) \
  /home/user/nikel-gki/gki/include/net/dst_ops.h \
  /home/user/nikel-gki/gki/include/uapi/linux/icmpv6.h \
  /home/user/nikel-gki/gki/include/net/netns/nexthop.h \
  /home/user/nikel-gki/gki/include/net/netns/ieee802154_6lowpan.h \
  /home/user/nikel-gki/gki/include/net/netns/sctp.h \
  /home/user/nikel-gki/gki/include/net/netns/netfilter.h \
    $(wildcard include/config/LWTUNNEL) \
    $(wildcard include/config/NETFILTER_FAMILY_ARP) \
    $(wildcard include/config/NETFILTER_FAMILY_BRIDGE) \
    $(wildcard include/config/NF_DEFRAG_IPV4) \
  /home/user/nikel-gki/gki/include/linux/netfilter_defs.h \
  /home/user/nikel-gki/gki/include/uapi/linux/netfilter.h \
  /home/user/nikel-gki/gki/include/linux/in.h \
  /home/user/nikel-gki/gki/include/uapi/linux/in.h \
  /home/user/nikel-gki/gki/include/linux/socket.h \
  arch/arm64/include/generated/uapi/asm/socket.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/socket.h \
  arch/arm64/include/generated/uapi/asm/sockios.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/sockios.h \
  /home/user/nikel-gki/gki/include/uapi/linux/sockios.h \
  /home/user/nikel-gki/gki/include/linux/uio.h \
    $(wildcard include/config/ARCH_HAS_COPY_MC) \
  /home/user/nikel-gki/gki/include/uapi/linux/uio.h \
  /home/user/nikel-gki/gki/include/uapi/linux/socket.h \
  /home/user/nikel-gki/gki/include/net/netns/conntrack.h \
    $(wildcard include/config/NF_CT_PROTO_DCCP) \
    $(wildcard include/config/NF_CT_PROTO_SCTP) \
    $(wildcard include/config/NF_CT_PROTO_GRE) \
    $(wildcard include/config/NF_CONNTRACK_EVENTS) \
    $(wildcard include/config/NF_CONNTRACK_LABELS) \
  /home/user/nikel-gki/gki/include/linux/netfilter/nf_conntrack_tcp.h \
  /home/user/nikel-gki/gki/include/uapi/linux/netfilter/nf_conntrack_tcp.h \
  /home/user/nikel-gki/gki/include/linux/netfilter/nf_conntrack_dccp.h \
  /home/user/nikel-gki/gki/include/uapi/linux/netfilter/nf_conntrack_tuple_common.h \
  /home/user/nikel-gki/gki/include/linux/netfilter/nf_conntrack_common.h \
  /home/user/nikel-gki/gki/include/uapi/linux/netfilter/nf_conntrack_common.h \
  /home/user/nikel-gki/gki/include/linux/netfilter/nf_conntrack_sctp.h \
  /home/user/nikel-gki/gki/include/uapi/linux/netfilter/nf_conntrack_sctp.h \
  /home/user/nikel-gki/gki/include/net/netns/nftables.h \
  /home/user/nikel-gki/gki/include/net/netns/xfrm.h \
  /home/user/nikel-gki/gki/include/uapi/linux/xfrm.h \
  /home/user/nikel-gki/gki/include/net/netns/mpls.h \
  /home/user/nikel-gki/gki/include/net/netns/can.h \
  /home/user/nikel-gki/gki/include/net/netns/xdp.h \
  /home/user/nikel-gki/gki/include/net/netns/smc.h \
  /home/user/nikel-gki/gki/include/net/netns/bpf.h \
  /home/user/nikel-gki/gki/include/net/netns/mctp.h \
  /home/user/nikel-gki/gki/include/net/net_trackers.h \
  /home/user/nikel-gki/gki/include/linux/ref_tracker.h \
    $(wildcard include/config/REF_TRACKER) \
  /home/user/nikel-gki/gki/include/linux/stackdepot.h \
    $(wildcard include/config/STACKDEPOT_ALWAYS_INIT) \
    $(wildcard include/config/STACKDEPOT) \
  /home/user/nikel-gki/gki/include/linux/ns_common.h \
  /home/user/nikel-gki/gki/include/linux/skbuff.h \
    $(wildcard include/config/BRIDGE_NETFILTER) \
    $(wildcard include/config/NET_TC_SKB_EXT) \
    $(wildcard include/config/MAX_SKB_FRAGS) \
    $(wildcard include/config/NET_SOCK_MSG) \
    $(wildcard include/config/SKB_EXTENSIONS) \
    $(wildcard include/config/WIRELESS) \
    $(wildcard include/config/IPV6_NDISC_NODETYPE) \
    $(wildcard include/config/NETFILTER_XT_TARGET_TRACE) \
    $(wildcard include/config/NET_SWITCHDEV) \
    $(wildcard include/config/NET_REDIRECT) \
    $(wildcard include/config/NETFILTER_SKIP_EGRESS) \
    $(wildcard include/config/NETWORK_SECMARK) \
    $(wildcard include/config/DEBUG_NET) \
    $(wildcard include/config/PAGE_POOL) \
    $(wildcard include/config/NETWORK_PHY_TIMESTAMPING) \
    $(wildcard include/config/MCTP_FLOWS) \
  /home/user/nikel-gki/gki/include/linux/bvec.h \
  /home/user/nikel-gki/gki/include/linux/highmem.h \
  /home/user/nikel-gki/gki/include/linux/fs.h \
    $(wildcard include/config/READ_ONLY_THP_FOR_FS) \
    $(wildcard include/config/FS_POSIX_ACL) \
    $(wildcard include/config/CGROUP_WRITEBACK) \
    $(wildcard include/config/IMA) \
    $(wildcard include/config/FILE_LOCKING) \
    $(wildcard include/config/FSNOTIFY) \
    $(wildcard include/config/FS_ENCRYPTION) \
    $(wildcard include/config/FS_VERITY) \
    $(wildcard include/config/EPOLL) \
    $(wildcard include/config/UNICODE) \
    $(wildcard include/config/QUOTA) \
    $(wildcard include/config/FS_DAX) \
    $(wildcard include/config/BLOCK) \
  /home/user/nikel-gki/gki/include/linux/wait_bit.h \
  /home/user/nikel-gki/gki/include/linux/kdev_t.h \
  /home/user/nikel-gki/gki/include/uapi/linux/kdev_t.h \
  /home/user/nikel-gki/gki/include/linux/dcache.h \
  /home/user/nikel-gki/gki/include/linux/rculist_bl.h \
  /home/user/nikel-gki/gki/include/linux/list_bl.h \
  /home/user/nikel-gki/gki/include/linux/bit_spinlock.h \
  /home/user/nikel-gki/gki/include/linux/lockref.h \
    $(wildcard include/config/ARCH_USE_CMPXCHG_LOCKREF) \
  /home/user/nikel-gki/gki/include/linux/stringhash.h \
    $(wildcard include/config/DCACHE_WORD_ACCESS) \
  /home/user/nikel-gki/gki/include/linux/path.h \
  /home/user/nikel-gki/gki/include/linux/list_lru.h \
  /home/user/nikel-gki/gki/include/linux/shrinker.h \
    $(wildcard include/config/SHRINKER_DEBUG) \
  /home/user/nikel-gki/gki/include/linux/capability.h \
  /home/user/nikel-gki/gki/include/uapi/linux/capability.h \
  /home/user/nikel-gki/gki/include/linux/semaphore.h \
  /home/user/nikel-gki/gki/include/linux/fcntl.h \
    $(wildcard include/config/ARCH_32BIT_OFF_T) \
  /home/user/nikel-gki/gki/include/uapi/linux/fcntl.h \
  /home/user/nikel-gki/gki/arch/arm64/include/uapi/asm/fcntl.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/fcntl.h \
  /home/user/nikel-gki/gki/include/uapi/linux/openat2.h \
  /home/user/nikel-gki/gki/include/linux/migrate_mode.h \
  /home/user/nikel-gki/gki/include/linux/percpu-rwsem.h \
  /home/user/nikel-gki/gki/include/linux/rcuwait.h \
  /home/user/nikel-gki/gki/include/linux/sched/signal.h \
    $(wildcard include/config/SCHED_AUTOGROUP) \
    $(wildcard include/config/BSD_PROCESS_ACCT) \
    $(wildcard include/config/TASKSTATS) \
  /home/user/nikel-gki/gki/include/linux/signal.h \
    $(wildcard include/config/DYNAMIC_SIGFRAME) \
  /home/user/nikel-gki/gki/include/linux/sched/jobctl.h \
  /home/user/nikel-gki/gki/include/linux/sched/task.h \
    $(wildcard include/config/GKI_DYNAMIC_TASK_STRUCT_SIZE) \
    $(wildcard include/config/GKI_TASK_STRUCT_VENDOR_SIZE_MAX) \
    $(wildcard include/config/HAVE_EXIT_THREAD) \
    $(wildcard include/config/ARCH_WANTS_DYNAMIC_TASK_STRUCT) \
    $(wildcard include/config/HAVE_ARCH_THREAD_STRUCT_WHITELIST) \
  /home/user/nikel-gki/gki/include/linux/uaccess.h \
    $(wildcard include/config/ARCH_HAS_SUBPAGE_FAULTS) \
  /home/user/nikel-gki/gki/include/linux/fault-inject-usercopy.h \
    $(wildcard include/config/FAULT_INJECTION_USERCOPY) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/uaccess.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/kernel-pgtable.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/asm-extable.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/extable.h \
    $(wildcard include/config/BPF_JIT) \
  /home/user/nikel-gki/gki/include/asm-generic/access_ok.h \
    $(wildcard include/config/ALTERNATE_USER_ADDRESS_SPACE) \
  /home/user/nikel-gki/gki/include/linux/cred.h \
  /home/user/nikel-gki/gki/include/linux/key.h \
    $(wildcard include/config/KEY_NOTIFICATIONS) \
  /home/user/nikel-gki/gki/include/linux/assoc_array.h \
    $(wildcard include/config/ASSOCIATIVE_ARRAY) \
  /home/user/nikel-gki/gki/include/linux/sched/user.h \
    $(wildcard include/config/VFIO_PCI_ZDEV_KVM) \
    $(wildcard include/config/IOMMUFD) \
    $(wildcard include/config/WATCH_QUEUE) \
  /home/user/nikel-gki/gki/include/linux/ratelimit.h \
  /home/user/nikel-gki/gki/include/linux/rcu_sync.h \
  /home/user/nikel-gki/gki/include/linux/delayed_call.h \
  /home/user/nikel-gki/gki/include/linux/uuid.h \
  /home/user/nikel-gki/gki/include/linux/errseq.h \
  /home/user/nikel-gki/gki/include/linux/ioprio.h \
  /home/user/nikel-gki/gki/include/linux/sched/rt.h \
    $(wildcard include/config/RT_SOFTIRQ_AWARE_SCHED) \
  /home/user/nikel-gki/gki/include/linux/iocontext.h \
    $(wildcard include/config/BLK_ICQ) \
  /home/user/nikel-gki/gki/include/uapi/linux/ioprio.h \
  /home/user/nikel-gki/gki/include/linux/fs_types.h \
  /home/user/nikel-gki/gki/include/linux/mount.h \
  /home/user/nikel-gki/gki/include/linux/mnt_idmapping.h \
  /home/user/nikel-gki/gki/include/linux/rw_hint.h \
  /home/user/nikel-gki/gki/include/uapi/linux/fs.h \
  /home/user/nikel-gki/gki/include/linux/quota.h \
    $(wildcard include/config/QUOTA_NETLINK_INTERFACE) \
  /home/user/nikel-gki/gki/include/uapi/linux/dqblk_xfs.h \
  /home/user/nikel-gki/gki/include/linux/dqblk_v1.h \
  /home/user/nikel-gki/gki/include/linux/dqblk_v2.h \
  /home/user/nikel-gki/gki/include/linux/dqblk_qtree.h \
  /home/user/nikel-gki/gki/include/linux/projid.h \
  /home/user/nikel-gki/gki/include/uapi/linux/quota.h \
  /home/user/nikel-gki/gki/include/linux/cacheflush.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/cacheflush.h \
  /home/user/nikel-gki/gki/include/linux/kgdb.h \
    $(wildcard include/config/HAVE_ARCH_KGDB) \
    $(wildcard include/config/KGDB) \
    $(wildcard include/config/SERIAL_KGDB_NMI) \
    $(wildcard include/config/KGDB_HONOUR_BLOCKLIST) \
  /home/user/nikel-gki/gki/include/linux/kprobes.h \
    $(wildcard include/config/KPROBES) \
    $(wildcard include/config/KRETPROBE_ON_RETHOOK) \
    $(wildcard include/config/KPROBES_SANITY_TEST) \
    $(wildcard include/config/OPTPROBES) \
    $(wildcard include/config/KPROBES_ON_FTRACE) \
  /home/user/nikel-gki/gki/include/linux/ftrace.h \
    $(wildcard include/config/HAVE_FUNCTION_GRAPH_RETVAL) \
    $(wildcard include/config/FUNCTION_TRACER) \
    $(wildcard include/config/DYNAMIC_FTRACE) \
    $(wildcard include/config/HAVE_DYNAMIC_FTRACE_WITH_ARGS) \
    $(wildcard include/config/DYNAMIC_FTRACE_WITH_REGS) \
    $(wildcard include/config/DYNAMIC_FTRACE_WITH_ARGS) \
    $(wildcard include/config/DYNAMIC_FTRACE_WITH_DIRECT_CALLS) \
    $(wildcard include/config/STACK_TRACER) \
    $(wildcard include/config/DYNAMIC_FTRACE_WITH_CALL_OPS) \
    $(wildcard include/config/FRAME_POINTER) \
    $(wildcard include/config/FUNCTION_GRAPH_RETVAL) \
    $(wildcard include/config/FUNCTION_PROFILER) \
    $(wildcard include/config/FTRACE_SYSCALLS) \
  /home/user/nikel-gki/gki/include/linux/trace_recursion.h \
    $(wildcard include/config/FTRACE_RECORD_RECURSION) \
    $(wildcard include/config/ARCH_WANTS_NO_INSTR) \
  /home/user/nikel-gki/gki/include/linux/interrupt.h \
    $(wildcard include/config/IRQ_FORCED_THREADING) \
    $(wildcard include/config/GENERIC_IRQ_PROBE) \
    $(wildcard include/config/IRQ_TIMINGS) \
  /home/user/nikel-gki/gki/include/linux/trace_clock.h \
  arch/arm64/include/generated/asm/trace_clock.h \
  /home/user/nikel-gki/gki/include/asm-generic/trace_clock.h \
  /home/user/nikel-gki/gki/include/linux/kallsyms.h \
    $(wildcard include/config/KALLSYMS_ALL) \
    $(wildcard include/config/KALLSYMS) \
  /home/user/nikel-gki/gki/include/linux/buildid.h \
    $(wildcard include/config/STACKTRACE_BUILD_ID) \
    $(wildcard include/config/CRASH_CORE) \
  /home/user/nikel-gki/gki/include/linux/mm.h \
    $(wildcard include/config/HAVE_ARCH_MMAP_RND_BITS) \
    $(wildcard include/config/HAVE_ARCH_MMAP_RND_COMPAT_BITS) \
    $(wildcard include/config/MEM_SOFT_DIRTY) \
    $(wildcard include/config/ARCH_USES_HIGH_VMA_FLAGS) \
    $(wildcard include/config/ARCH_HAS_PKEYS) \
    $(wildcard include/config/PPC) \
    $(wildcard include/config/X86_USER_SHADOW_STACK) \
    $(wildcard include/config/X86) \
    $(wildcard include/config/PARISC) \
    $(wildcard include/config/IA64) \
    $(wildcard include/config/SPARC64) \
    $(wildcard include/config/HAVE_ARCH_USERFAULTFD_MINOR) \
    $(wildcard include/config/SHMEM) \
    $(wildcard include/config/MIGRATION) \
    $(wildcard include/config/ARCH_HAS_PTE_SPECIAL) \
    $(wildcard include/config/DEBUG_VM_RB) \
    $(wildcard include/config/PAGE_POISONING) \
    $(wildcard include/config/INIT_ON_ALLOC_DEFAULT_ON) \
    $(wildcard include/config/INIT_ON_FREE_DEFAULT_ON) \
    $(wildcard include/config/DEBUG_PAGEALLOC) \
    $(wildcard include/config/ARCH_WANT_OPTIMIZE_DAX_VMEMMAP) \
    $(wildcard include/config/HUGETLBFS) \
    $(wildcard include/config/MAPPING_DIRTY_HELPERS) \
  /home/user/nikel-gki/gki/include/linux/range.h \
  /home/user/nikel-gki/gki/include/linux/page_ext.h \
    $(wildcard include/config/PAGE_PINNER) \
  /home/user/nikel-gki/gki/include/linux/stacktrace.h \
    $(wildcard include/config/ARCH_STACKWALK) \
    $(wildcard include/config/STACKTRACE) \
    $(wildcard include/config/HAVE_RELIABLE_STACKTRACE) \
  /home/user/nikel-gki/gki/include/linux/page_ref.h \
    $(wildcard include/config/DEBUG_PAGE_REF) \
  /home/user/nikel-gki/gki/include/linux/pgsize_migration_inline.h \
  /home/user/nikel-gki/gki/include/linux/page_pinner.h \
  /home/user/nikel-gki/gki/include/linux/memremap.h \
    $(wildcard include/config/DEVICE_PRIVATE) \
    $(wildcard include/config/PCI_P2PDMA) \
  /home/user/nikel-gki/gki/include/linux/ioport.h \
  /home/user/nikel-gki/gki/include/linux/huge_mm.h \
  /home/user/nikel-gki/gki/include/linux/sched/coredump.h \
    $(wildcard include/config/CORE_DUMP_DEFAULT_ELF_HEADERS) \
  /home/user/nikel-gki/gki/include/linux/vmstat.h \
    $(wildcard include/config/VM_EVENT_COUNTERS) \
    $(wildcard include/config/DEBUG_TLBFLUSH) \
    $(wildcard include/config/PER_VMA_LOCK_STATS) \
  /home/user/nikel-gki/gki/include/linux/vm_event_item.h \
    $(wildcard include/config/MEMORY_BALLOON) \
    $(wildcard include/config/BALLOON_COMPACTION) \
    $(wildcard include/config/ZSWAP) \
  /home/user/nikel-gki/gki/include/linux/module.h \
    $(wildcard include/config/MODULES_TREE_LOOKUP) \
    $(wildcard include/config/ARCH_USES_CFI_TRAPS) \
    $(wildcard include/config/BPF_EVENTS) \
    $(wildcard include/config/DEBUG_INFO_BTF_MODULES) \
    $(wildcard include/config/EVENT_TRACING) \
    $(wildcard include/config/MODULE_UNLOAD) \
    $(wildcard include/config/MITIGATION_ITS) \
    $(wildcard include/config/CONSTRUCTORS) \
    $(wildcard include/config/FUNCTION_ERROR_INJECTION) \
    $(wildcard include/config/RETPOLINE) \
    $(wildcard include/config/MODULE_SIG) \
  /home/user/nikel-gki/gki/include/linux/kmod.h \
  /home/user/nikel-gki/gki/include/linux/umh.h \
  /home/user/nikel-gki/gki/include/linux/elf.h \
    $(wildcard include/config/ARCH_USE_GNU_PROPERTY) \
    $(wildcard include/config/ARCH_HAVE_ELF_PROT) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/elf.h \
    $(wildcard include/config/COMPAT_VDSO) \
  arch/arm64/include/generated/asm/user.h \
  /home/user/nikel-gki/gki/include/asm-generic/user.h \
  /home/user/nikel-gki/gki/include/uapi/linux/elf.h \
  /home/user/nikel-gki/gki/include/uapi/linux/elf-em.h \
  /home/user/nikel-gki/gki/include/linux/moduleparam.h \
    $(wildcard include/config/ALPHA) \
    $(wildcard include/config/PPC64) \
  /home/user/nikel-gki/gki/include/linux/rbtree_latch.h \
  /home/user/nikel-gki/gki/include/linux/error-injection.h \
  /home/user/nikel-gki/gki/include/asm-generic/error-injection.h \
  /home/user/nikel-gki/gki/include/linux/dynamic_debug.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/module.h \
    $(wildcard include/config/ARM64_ERRATUM_843419) \
  /home/user/nikel-gki/gki/include/asm-generic/module.h \
    $(wildcard include/config/HAVE_MOD_ARCH_SPECIFIC) \
    $(wildcard include/config/MODULES_USE_ELF_REL) \
    $(wildcard include/config/MODULES_USE_ELF_RELA) \
  /home/user/nikel-gki/gki/include/linux/ptrace.h \
  /home/user/nikel-gki/gki/include/linux/pid_namespace.h \
    $(wildcard include/config/MEMFD_CREATE) \
    $(wildcard include/config/PID_NS) \
  /home/user/nikel-gki/gki/include/linux/nsproxy.h \
  /home/user/nikel-gki/gki/include/uapi/linux/ptrace.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/ftrace.h \
  /home/user/nikel-gki/gki/include/linux/compat.h \
    $(wildcard include/config/ARCH_HAS_SYSCALL_WRAPPER) \
    $(wildcard include/config/X86_X32_ABI) \
    $(wildcard include/config/COMPAT_OLD_SIGACTION) \
    $(wildcard include/config/ODD_RT_SIGACTION) \
  /home/user/nikel-gki/gki/include/uapi/linux/if.h \
  /home/user/nikel-gki/gki/include/uapi/linux/hdlc/ioctl.h \
  /home/user/nikel-gki/gki/include/uapi/linux/aio_abi.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/syscall_wrapper.h \
  /home/user/nikel-gki/gki/include/linux/freelist.h \
  /home/user/nikel-gki/gki/include/linux/rethook.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/kprobes.h \
  /home/user/nikel-gki/gki/include/asm-generic/kprobes.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/kgdb.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/debug-monitors.h \
  /home/user/nikel-gki/gki/include/asm-generic/cacheflush.h \
  /home/user/nikel-gki/gki/include/linux/kmsan.h \
  /home/user/nikel-gki/gki/include/linux/dma-direction.h \
  /home/user/nikel-gki/gki/include/linux/highmem-internal.h \
  /home/user/nikel-gki/gki/include/net/checksum.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/checksum.h \
  /home/user/nikel-gki/gki/include/asm-generic/checksum.h \
  /home/user/nikel-gki/gki/include/linux/dma-mapping.h \
    $(wildcard include/config/DMA_API_DEBUG) \
    $(wildcard include/config/HAS_DMA) \
    $(wildcard include/config/NEED_DMA_MAP_STATE) \
  /home/user/nikel-gki/gki/include/linux/device.h \
    $(wildcard include/config/HAS_IOMEM) \
    $(wildcard include/config/GENERIC_MSI_IRQ) \
    $(wildcard include/config/ENERGY_MODEL) \
    $(wildcard include/config/PINCTRL) \
    $(wildcard include/config/DMA_OPS) \
    $(wildcard include/config/DMA_DECLARE_COHERENT) \
    $(wildcard include/config/DMA_CMA) \
    $(wildcard include/config/SWIOTLB) \
    $(wildcard include/config/SWIOTLB_DYNAMIC) \
    $(wildcard include/config/ARCH_HAS_SYNC_DMA_FOR_DEVICE) \
    $(wildcard include/config/ARCH_HAS_SYNC_DMA_FOR_CPU) \
    $(wildcard include/config/ARCH_HAS_SYNC_DMA_FOR_CPU_ALL) \
    $(wildcard include/config/DMA_OPS_BYPASS) \
    $(wildcard include/config/PM) \
    $(wildcard include/config/OF) \
    $(wildcard include/config/DEVTMPFS) \
  /home/user/nikel-gki/gki/include/linux/dev_printk.h \
  /home/user/nikel-gki/gki/include/linux/energy_model.h \
    $(wildcard include/config/SCHED_DEBUG) \
  /home/user/nikel-gki/gki/include/linux/sched/cpufreq.h \
    $(wildcard include/config/CPU_FREQ) \
  /home/user/nikel-gki/gki/include/linux/sched/topology.h \
    $(wildcard include/config/SCHED_CLUSTER) \
    $(wildcard include/config/SCHED_MC) \
    $(wildcard include/config/CPU_FREQ_GOV_SCHEDUTIL) \
  /home/user/nikel-gki/gki/include/linux/sched/idle.h \
  /home/user/nikel-gki/gki/include/linux/sched/sd_flags.h \
  /home/user/nikel-gki/gki/include/linux/klist.h \
  /home/user/nikel-gki/gki/include/linux/pm.h \
    $(wildcard include/config/VT_CONSOLE_SLEEP) \
    $(wildcard include/config/CXL_SUSPEND) \
    $(wildcard include/config/PM_CLK) \
    $(wildcard include/config/PM_GENERIC_DOMAINS) \
  /home/user/nikel-gki/gki/include/linux/device/bus.h \
    $(wildcard include/config/ACPI) \
  /home/user/nikel-gki/gki/include/linux/device/class.h \
  /home/user/nikel-gki/gki/include/linux/device/driver.h \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/device.h \
  /home/user/nikel-gki/gki/include/linux/pm_wakeup.h \
  /home/user/nikel-gki/gki/include/linux/scatterlist.h \
    $(wildcard include/config/NEED_SG_DMA_LENGTH) \
    $(wildcard include/config/NEED_SG_DMA_FLAGS) \
    $(wildcard include/config/DEBUG_SG) \
    $(wildcard include/config/SGL_ALLOC) \
    $(wildcard include/config/ARCH_NO_SG_CHAIN) \
    $(wildcard include/config/SG_POOL) \
  /home/user/nikel-gki/gki/include/linux/mem_encrypt.h \
    $(wildcard include/config/ARCH_HAS_MEM_ENCRYPT) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/mem_encrypt.h \
  /home/user/nikel-gki/gki/include/linux/netdev_features.h \
  /home/user/nikel-gki/gki/include/net/flow_dissector.h \
  /home/user/nikel-gki/gki/include/uapi/linux/if_ether.h \
  /home/user/nikel-gki/gki/include/uapi/linux/if_packet.h \
  /home/user/nikel-gki/gki/include/net/net_debug.h \
  /home/user/nikel-gki/gki/include/linux/seq_file_net.h \
  /home/user/nikel-gki/gki/include/linux/seq_file.h \
  /home/user/nikel-gki/gki/include/linux/string_helpers.h \
  /home/user/nikel-gki/gki/include/linux/ctype.h \
  /home/user/nikel-gki/gki/include/linux/string_choices.h \
  /home/user/nikel-gki/gki/include/net/netprio_cgroup.h \
  /home/user/nikel-gki/gki/include/linux/cgroup.h \
    $(wildcard include/config/DEBUG_CGROUP_REF) \
    $(wildcard include/config/CGROUP_CPUACCT) \
    $(wildcard include/config/CGROUP_DATA) \
    $(wildcard include/config/CGROUP_BPF) \
  /home/user/nikel-gki/gki/include/uapi/linux/cgroupstats.h \
  /home/user/nikel-gki/gki/include/uapi/linux/taskstats.h \
  /home/user/nikel-gki/gki/include/linux/user_namespace.h \
    $(wildcard include/config/INOTIFY_USER) \
    $(wildcard include/config/FANOTIFY) \
    $(wildcard include/config/PERSISTENT_KEYRINGS) \
  /home/user/nikel-gki/gki/include/linux/kernel_stat.h \
  /home/user/nikel-gki/gki/include/linux/cgroup-defs.h \
    $(wildcard include/config/CGROUP_NET_CLASSID) \
  /home/user/nikel-gki/gki/include/linux/bpf-cgroup-defs.h \
    $(wildcard include/config/BPF_LSM) \
  /home/user/nikel-gki/gki/include/linux/psi_types.h \
  /home/user/nikel-gki/gki/include/linux/kthread.h \
  /home/user/nikel-gki/gki/include/linux/cgroup_subsys.h \
    $(wildcard include/config/CGROUP_DEVICE) \
    $(wildcard include/config/CGROUP_FREEZER) \
    $(wildcard include/config/CGROUP_PERF) \
    $(wildcard include/config/CGROUP_HUGETLB) \
    $(wildcard include/config/CGROUP_PIDS) \
    $(wildcard include/config/CGROUP_RDMA) \
    $(wildcard include/config/CGROUP_MISC) \
    $(wildcard include/config/CGROUP_DEBUG) \
  /home/user/nikel-gki/gki/include/linux/cgroup_refcnt.h \
  /home/user/nikel-gki/gki/include/uapi/linux/neighbour.h \
  /home/user/nikel-gki/gki/include/linux/netlink.h \
  /home/user/nikel-gki/gki/include/net/scm.h \
    $(wildcard include/config/SECURITY_NETWORK) \
  /home/user/nikel-gki/gki/include/linux/net.h \
  /home/user/nikel-gki/gki/include/linux/sockptr.h \
  /home/user/nikel-gki/gki/include/uapi/linux/net.h \
  /home/user/nikel-gki/gki/include/linux/security.h \
    $(wildcard include/config/SECURITY_INFINIBAND) \
    $(wildcard include/config/SECURITY_NETWORK_XFRM) \
    $(wildcard include/config/SECURITY_PATH) \
    $(wildcard include/config/SECURITYFS) \
  /home/user/nikel-gki/gki/include/linux/kernel_read_file.h \
  /home/user/nikel-gki/gki/include/linux/file.h \
  /home/user/nikel-gki/gki/include/net/compat.h \
  /home/user/nikel-gki/gki/include/uapi/linux/netlink.h \
  /home/user/nikel-gki/gki/include/uapi/linux/netdevice.h \
  /home/user/nikel-gki/gki/include/linux/if_ether.h \
  /home/user/nikel-gki/gki/include/linux/if_link.h \
  /home/user/nikel-gki/gki/include/uapi/linux/if_link.h \
  /home/user/nikel-gki/gki/include/uapi/linux/if_bonding.h \
  /home/user/nikel-gki/gki/include/uapi/linux/pkt_cls.h \
    $(wildcard include/config/NET_CLS_ACT) \
  /home/user/nikel-gki/gki/include/uapi/linux/pkt_sched.h \
  /home/user/nikel-gki/gki/include/uapi/linux/netdev.h \
  /home/user/nikel-gki/gki/include/linux/hashtable.h \
  /home/user/nikel-gki/gki/include/linux/page_counter.h \
  /home/user/nikel-gki/gki/include/linux/memcontrol.h \
  /home/user/nikel-gki/gki/include/linux/vmpressure.h \
  /home/user/nikel-gki/gki/include/linux/eventfd.h \
  /home/user/nikel-gki/gki/include/uapi/linux/eventfd.h \
  /home/user/nikel-gki/gki/include/linux/writeback.h \
  /home/user/nikel-gki/gki/include/linux/flex_proportions.h \
  /home/user/nikel-gki/gki/include/linux/backing-dev-defs.h \
    $(wildcard include/config/DEBUG_FS) \
  /home/user/nikel-gki/gki/include/linux/blk_types.h \
    $(wildcard include/config/FAIL_MAKE_REQUEST) \
    $(wildcard include/config/BLK_CGROUP_IOCOST) \
    $(wildcard include/config/BLK_INLINE_ENCRYPTION) \
    $(wildcard include/config/DM_DEFAULT_KEY) \
    $(wildcard include/config/BLK_DEV_INTEGRITY) \
  /home/user/nikel-gki/gki/include/linux/bio.h \
  /home/user/nikel-gki/gki/include/linux/mempool.h \
  /home/user/nikel-gki/gki/include/linux/rculist_nulls.h \
  /home/user/nikel-gki/gki/include/linux/poll.h \
  /home/user/nikel-gki/gki/include/uapi/linux/poll.h \
  arch/arm64/include/generated/uapi/asm/poll.h \
  /home/user/nikel-gki/gki/include/uapi/asm-generic/poll.h \
  /home/user/nikel-gki/gki/include/uapi/linux/eventpoll.h \
  /home/user/nikel-gki/gki/include/linux/indirect_call_wrapper.h \
  /home/user/nikel-gki/gki/include/net/dst.h \
  /home/user/nikel-gki/gki/include/linux/rtnetlink.h \
    $(wildcard include/config/NET_INGRESS) \
  /home/user/nikel-gki/gki/include/uapi/linux/rtnetlink.h \
  /home/user/nikel-gki/gki/include/uapi/linux/if_addr.h \
  /home/user/nikel-gki/gki/include/linux/rcuref.h \
  /home/user/nikel-gki/gki/include/net/neighbour.h \
  /home/user/nikel-gki/gki/include/net/rtnetlink.h \
  /home/user/nikel-gki/gki/include/net/netlink.h \
  /home/user/nikel-gki/gki/include/net/tcp_states.h \
  /home/user/nikel-gki/gki/include/linux/net_tstamp.h \
  /home/user/nikel-gki/gki/include/uapi/linux/net_tstamp.h \
  /home/user/nikel-gki/gki/include/net/l3mdev.h \
  /home/user/nikel-gki/gki/include/net/fib_rules.h \
  /home/user/nikel-gki/gki/include/uapi/linux/fib_rules.h \
  /home/user/nikel-gki/gki/include/net/fib_notifier.h \
  /home/user/nikel-gki/gki/include/net/genetlink.h \
  /home/user/nikel-gki/gki/include/linux/genetlink.h \
  /home/user/nikel-gki/gki/include/uapi/linux/genetlink.h \
  /home/user/nikel-gki/gki/include/linux/zlib.h \
  /home/user/nikel-gki/gki/include/linux/zconf.h \
  /home/user/nikel-gki/gki/include/linux/crc32.h \
  /home/user/nikel-gki/gki/include/linux/bitrev.h \
    $(wildcard include/config/HAVE_ARCH_BITREVERSE) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/bitrev.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/include/osal_typedef.h \
    $(wildcard include/config/EARLYSUSPEND) \
    $(wildcard include/config/PM_WAKELOCKS) \
  include/generated/uapi/linux/version.h \
  /home/user/nikel-gki/gki/include/linux/cdev.h \
  /home/user/nikel-gki/gki/include/linux/proc_fs.h \
    $(wildcard include/config/PROC_PID_ARCH_STATUS) \
  /home/user/nikel-gki/gki/include/linux/firmware.h \
    $(wildcard include/config/FW_LOADER) \
    $(wildcard include/config/FW_UPLOAD) \
  /home/user/nikel-gki/gki/include/linux/fb.h \
    $(wildcard include/config/GUMSTIX_AM200EPD) \
    $(wildcard include/config/FB_NOTIFY) \
    $(wildcard include/config/FB_DEFERRED_IO) \
    $(wildcard include/config/FB_TILEBLITTING) \
    $(wildcard include/config/FB_BACKLIGHT) \
    $(wildcard include/config/FB_FOREIGN_ENDIAN) \
    $(wildcard include/config/FB_BOTH_ENDIAN) \
    $(wildcard include/config/FB_BIG_ENDIAN) \
    $(wildcard include/config/FB_LITTLE_ENDIAN) \
    $(wildcard include/config/VIDEO_NOMODESET) \
  /home/user/nikel-gki/gki/include/uapi/linux/fb.h \
  /home/user/nikel-gki/gki/include/linux/i2c.h \
    $(wildcard include/config/I2C) \
    $(wildcard include/config/I2C_SLAVE) \
    $(wildcard include/config/I2C_BOARDINFO) \
    $(wildcard include/config/I2C_MUX) \
  /home/user/nikel-gki/gki/include/linux/acpi.h \
    $(wildcard include/config/ACPI_DEBUGGER) \
    $(wildcard include/config/ACPI_TABLE_LIB) \
    $(wildcard include/config/LOONGARCH) \
    $(wildcard include/config/ACPI_PROCESSOR_CSTATE) \
    $(wildcard include/config/ACPI_HOTPLUG_CPU) \
    $(wildcard include/config/ACPI_HOTPLUG_IOAPIC) \
    $(wildcard include/config/X86_IO_APIC) \
    $(wildcard include/config/ACPI_WMI) \
    $(wildcard include/config/ACPI_NUMA) \
    $(wildcard include/config/HIBERNATION) \
    $(wildcard include/config/ACPI_HOTPLUG_MEMORY) \
    $(wildcard include/config/ACPI_CONTAINER) \
    $(wildcard include/config/ACPI_GTDT) \
    $(wildcard include/config/SUSPEND) \
    $(wildcard include/config/GPIOLIB) \
    $(wildcard include/config/ACPI_TABLE_UPGRADE) \
    $(wildcard include/config/ACPI_WATCHDOG) \
    $(wildcard include/config/ACPI_SPCR_TABLE) \
    $(wildcard include/config/ACPI_GENERIC_GSI) \
    $(wildcard include/config/ACPI_LPIT) \
    $(wildcard include/config/ACPI_PROCESSOR_IDLE) \
    $(wildcard include/config/ACPI_PPTT) \
    $(wildcard include/config/ACPI_PCC) \
    $(wildcard include/config/ACPI_FFH) \
  /home/user/nikel-gki/gki/include/linux/resource_ext.h \
  /home/user/nikel-gki/gki/include/linux/mod_devicetable.h \
  /home/user/nikel-gki/gki/include/uapi/linux/mei.h \
  /home/user/nikel-gki/gki/include/uapi/linux/mei_uuid.h \
  /home/user/nikel-gki/gki/include/linux/property.h \
  /home/user/nikel-gki/gki/include/acpi/acpi.h \
  /home/user/nikel-gki/gki/include/acpi/platform/acenv.h \
  /home/user/nikel-gki/gki/include/acpi/platform/acgcc.h \
  /home/user/nikel-gki/gki/include/acpi/platform/aclinux.h \
    $(wildcard include/config/ACPI_REDUCED_HARDWARE_ONLY) \
    $(wildcard include/config/ACPI_DEBUG) \
  /home/user/nikel-gki/gki/include/acpi/acnames.h \
  /home/user/nikel-gki/gki/include/acpi/actypes.h \
  /home/user/nikel-gki/gki/include/acpi/acexcep.h \
  /home/user/nikel-gki/gki/include/acpi/actbl.h \
  /home/user/nikel-gki/gki/include/acpi/actbl1.h \
  /home/user/nikel-gki/gki/include/acpi/actbl2.h \
  /home/user/nikel-gki/gki/include/acpi/actbl3.h \
  /home/user/nikel-gki/gki/include/acpi/acrestyp.h \
  /home/user/nikel-gki/gki/include/acpi/platform/acenvex.h \
  /home/user/nikel-gki/gki/include/acpi/platform/aclinuxex.h \
  /home/user/nikel-gki/gki/include/acpi/platform/acgccex.h \
  /home/user/nikel-gki/gki/include/acpi/acoutput.h \
  /home/user/nikel-gki/gki/include/acpi/acpiosxf.h \
  /home/user/nikel-gki/gki/include/acpi/acpixf.h \
  /home/user/nikel-gki/gki/include/acpi/acconfig.h \
  /home/user/nikel-gki/gki/include/acpi/acbuffer.h \
  /home/user/nikel-gki/gki/include/acpi/acpi_numa.h \
    $(wildcard include/config/ACPI_HMAT) \
  /home/user/nikel-gki/gki/include/linux/regulator/consumer.h \
    $(wildcard include/config/REGULATOR) \
  /home/user/nikel-gki/gki/include/linux/suspend.h \
    $(wildcard include/config/VT) \
    $(wildcard include/config/HIBERNATION_SNAPSHOT_DEV) \
    $(wildcard include/config/PM_SLEEP_DEBUG) \
    $(wildcard include/config/PM_AUTOSLEEP) \
  /home/user/nikel-gki/gki/include/linux/swap.h \
    $(wildcard include/config/THP_SWAP) \
  /home/user/nikel-gki/gki/include/linux/node.h \
    $(wildcard include/config/HMEM_REPORTING) \
  /home/user/nikel-gki/gki/include/linux/pagemap.h \
  /home/user/nikel-gki/gki/include/linux/hugetlb_inline.h \
  /home/user/nikel-gki/gki/include/uapi/linux/mempolicy.h \
  /home/user/nikel-gki/gki/include/linux/freezer.h \
  /home/user/nikel-gki/gki/include/linux/rtmutex.h \
    $(wildcard include/config/DEBUG_RT_MUTEXES) \
  /home/user/nikel-gki/gki/include/linux/irqdomain.h \
    $(wildcard include/config/IRQ_DOMAIN_NOMAP) \
  /home/user/nikel-gki/gki/include/linux/irqdomain_defs.h \
  /home/user/nikel-gki/gki/include/linux/of.h \
    $(wildcard include/config/OF_DYNAMIC) \
    $(wildcard include/config/SPARC) \
    $(wildcard include/config/OF_PROMTREE) \
    $(wildcard include/config/OF_KOBJ) \
    $(wildcard include/config/OF_NUMA) \
    $(wildcard include/config/OF_OVERLAY) \
  /home/user/nikel-gki/gki/include/uapi/linux/i2c.h \
  /home/user/nikel-gki/gki/include/linux/backlight.h \
    $(wildcard include/config/BACKLIGHT_CLASS_DEVICE) \
  /home/user/nikel-gki/gki/arch/arm64/include/asm/fb.h \
  /home/user/nikel-gki/gki/include/asm-generic/fb.h \
  /home/user/nikel-gki/gki/include/linux/platform_device.h \
    $(wildcard include/config/HIBERNATE_CALLBACKS) \
    $(wildcard include/config/SUPERH) \
  /home/user/nikel-gki/gki/include/linux/kfifo.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/shim/linux/wakelock.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/include/stp_dbg.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/include/osal.h \
    $(wildcard include/config/MTK_GMO_RAM_OPTIMIZE) \
    $(wildcard include/config/MT_ENG_BUILD) \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/include/btm_core.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/include/stp_wmt.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/include/wmt_plat.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/include/stp_exp.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/common_detect/wmt_stp_exp.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/shim/mtk_wcn_cmb_stub.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/include/wmt_idc.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/btif/inc/mtk_btif_exp.h \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/mt6797/include/mtk_wcn_consys_hw.h \
    $(wildcard include/config/ARCH_MT6797) \
    $(wildcard include/config/MTK_GPIO_LEGACY) \
  /home/user/nikel-gki/device/nikel/kmod/connectivity/shim/sync_write.h \
  /home/user/nikel-gki/gki/include/linux/of_irq.h \
    $(wildcard include/config/PPC32) \
    $(wildcard include/config/PPC_PMAC) \
    $(wildcard include/config/OF_IRQ) \
  /home/user/nikel-gki/gki/include/linux/of_address.h \
    $(wildcard include/config/OF_ADDRESS) \

/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/stp_dbg.o: $(deps_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/stp_dbg.o)

$(deps_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/stp_dbg.o):
