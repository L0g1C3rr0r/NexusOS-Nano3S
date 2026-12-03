# RC11 runtime source verification

RC11 binary publication is pending confirmation of the source used for the XuanTie runtime libraries. On December 3, 2026 the project requested the matching sources, downstream patches and build configuration from XuanTie support. The request names Linux SDK V1.3.2, GCC toolchain V3.4.1, build `B-20260514`, and the RV64 XuanTie LP64D variant.

## What was verified

The SDK pins `Xuantie-900-gcc-linux-6.6.36-glibc-x86_64-V3.4.1.tar.gz` to SHA-256 `0c7baf2e9fcd202487775730f11e8357d444e5a149aab20c53586094c0aae7ec`. The compiler in the release builder identifies itself as GCC 14.3.0, build B-20260514. XuanTie documents this toolchain version in its Linux SDK. [SDK Dockerfile](../../../docker/Dockerfile) · [Vendor Yocto manual](https://support.xrvm.cn/software/linux-sdk/yocto-user-manual/)

The signed OTA and USB comparison passed for the RC11 candidate. The following full-file SHA-256 values were read from the packed USB root filesystem and also matched the release builder's root filesystem. The ELF `.text` sections of all three files matched the toolchain sysroot copies. For libc and libgcc the code also matched the explicit `lib64xthead/lp64d` copies.

| Packed file | SHA-256 |
| --- | --- |
| `/lib/libc.so.6` | `1d330cced2fa6dad806d8a36ebb1be22e3cf363b8dda7a81b7cd129b7c413923` |
| `/lib/ld-linux-riscv64-lp64d.so.1` | `c583f0eb38a3732ca07ac51c7b5c2b590b7863550d5f59009c67ed4aeb833827` |
| `/lib/libgcc_s.so.1` | `b7fcd11f38b6f3139eba49aac2b0d2f1133a31f61a78b26540a3f766d36b4e40` |

These results apply to the signed AUP with SHA-256 `3d2580d8e6893fae949b80afac83f2cd9fd4bb69a37e27a5a0516bacd968323a` and USB image with SHA-256 `255da1868f0c30d8bdcb3fc7c827cd606ae08dfced5c8a71badccbd322982147`. The RC11 package inventories come from the final Yocto image run. [Root filesystem licenses](rootfs-licenses.txt) · [Application licenses](app-licenses.txt)

## Source findings

- **GCC and libgcc.** XuanTie published commit `3f7b8eff597d822d53988fcbaf4eaab8043de4aa` with the message “gcc: Update to Xuantie V3.4.1”. Its GCC base version is 14.3.0. That identifies a vendor source candidate. We requested confirmation that the May 14 toolchain was built with these libgcc sources and disclosure of any additional patches. [Vendor commit](https://github.com/XUANTIE-RV/gcc/commit/3f7b8eff597d822d53988fcbaf4eaab8043de4aa)
- **glibc and the dynamic loader.** Both packed libraries identify themselves as version 2.38. The external library's debug records reference `sysdeps/riscv/multiarch/memcpy-memmove-rvv.S` and `sysdeps/riscv/multiarch/memcpy-memmove-generic.S`. Both paths are absent from the upstream glibc 2.38 release at `36f2487f13e3540be9ee0fb51876b1da72176d3f`. The vendor's public v3 toolchain tree pins glibc 2.33, and the checked vendor glibc main revision identifies itself as development version 2.34.9000. We need the vendor's 2.38 source tree or its base revision and patch set. [Vendor toolchain tree](https://github.com/XUANTIE-RV/xuantie-gnu-toolchain/tree/c66309b74edd581125a8165f07296c85d3fa71c9) · [Vendor glibc version file](https://github.com/XUANTIE-RV/glibc/blob/9d3c9a046a2d7cfc9cad18675612e5916c65d7d7/version.h)

When matching sources arrive, check the supplied revisions, patches and build inputs against these libraries. Record the source checksums and make the corresponding source available with the release before promoting RC11 in the dashboard.
