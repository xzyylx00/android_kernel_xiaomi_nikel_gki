savedcmd_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/dbg_core.o := clang -Wp,-MMD,/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/.dbg_core.o.d -nostdinc -I/home/user/nikel-gki/gki/arch/arm64/include -I./arch/arm64/include/generated -I/home/user/nikel-gki/gki/include -I./include -I/home/user/nikel-gki/gki/arch/arm64/include/uapi -I./arch/arm64/include/generated/uapi -I/home/user/nikel-gki/gki/include/uapi -I./include/generated/uapi -include /home/user/nikel-gki/gki/include/linux/compiler-version.h -include /home/user/nikel-gki/gki/include/linux/kconfig.h -include /home/user/nikel-gki/gki/include/linux/compiler_types.h -D__KERNEL__ --target=aarch64-linux-gnu -fintegrated-as -Werror=unknown-warning-option -Werror=ignored-optimization-argument -Werror=option-ignored -Werror=unused-command-line-argument -mlittle-endian -DKASAN_SHADOW_SCALE_SHIFT= -fmacro-prefix-map=/home/user/nikel-gki/gki/= -Werror -std=gnu11 -fshort-wchar -funsigned-char -fno-common -fno-PIE -fno-strict-aliasing -mgeneral-regs-only -DCONFIG_CC_HAS_K_CONSTRAINT=1 -Wno-psabi -fno-asynchronous-unwind-tables -fno-unwind-tables -mbranch-protection=pac-ret+bti -Wa,-march=armv8.5-a -DARM64_ASM_ARCH='"armv8.5-a"' -DKASAN_SHADOW_SCALE_SHIFT= -fno-delete-null-pointer-checks -Os -fstack-protector-strong -fno-omit-frame-pointer -fno-optimize-sibling-calls -ftrivial-auto-var-init=zero -falign-functions=4 -fstrict-flex-arrays=3 -fno-strict-overflow -fno-stack-check -fno-builtin-wcslen -Wall -Wundef -Werror=implicit-function-declaration -Werror=implicit-int -Werror=return-type -Werror=strict-prototypes -Wno-format-security -Wno-trigraphs -Wno-frame-address -Wno-address-of-packed-member -Wframe-larger-than=2048 -Wno-gnu -Wno-unused-but-set-variable -Wno-unused-const-variable -Wvla -Wno-pointer-sign -Wcast-function-type -Wimplicit-fallthrough -Werror=date-time -Werror=incompatible-pointer-types -Wenum-conversion -Wno-unused-but-set-variable -Wno-unused-const-variable -Wno-pointer-to-enum-cast -Wno-tautological-constant-out-of-range-compare -Wno-unaligned-access -Wno-cast-function-type-strict -Wno-enum-compare-conditional -Wno-missing-field-initializers -Wno-type-limits -Wno-shift-negative-value -Wno-enum-enum-conversion -Wno-initializer-overrides -Wno-sign-compare -mstack-protector-guard=sysreg -mstack-protector-guard-reg=sp_el0 -mstack-protector-guard-offset=1144 -I/home/user/nikel-gki/device/nikel/kmod/connectivity/btif/inc -I/home/user/nikel-gki/device/nikel/kmod/connectivity/btif/plat_inc -I/home/user/nikel-gki/device/nikel/kmod/connectivity/shim -include /home/user/nikel-gki/device/nikel/kmod/connectivity/shim/compat.h -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/include -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/include -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/include -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/linux/pri/include -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/common_detect -I/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/mt6797/include -Wno-undef -Wno-error  -DMODULE  -DKBUILD_BASENAME='"dbg_core"' -DKBUILD_MODNAME='"nikel_wmt"' -D__KBUILD_MODNAME=kmod_nikel_wmt -c -o /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/dbg_core.o /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/dbg_core.c  

source_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/dbg_core.o := /home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/dbg_core.c

deps_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/dbg_core.o := \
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

/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/dbg_core.o: $(deps_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/dbg_core.o)

$(deps_/home/user/nikel-gki/device/nikel/kmod/connectivity/wmt/core/dbg_core.o):
