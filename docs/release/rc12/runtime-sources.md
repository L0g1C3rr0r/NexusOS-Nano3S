# RC12 runtime source record

Firmware source commit `82abea8f` selects the Nexus Yocto distribution. It builds glibc 2.36 and libgcc from GCC 12.2.0. The target uses the RV64 LP64D ABI. The release builder uses the Canaan SDK’s pinned XuanTie Yocto layer archive at revision `0ff6ba270ee1838da932d20c7e20352d15e984a0`. [Distribution configuration](../../../build/yocto/meta-canaan/conf/distro/nexus-nano3s.conf) · [Build and verification instructions](../../NEXUS-RELEASE.md)

| Input | Pinned revision or SHA-256 |
| --- | --- |
| glibc Git revision | `c399271c10bd00714504e8d4dfbec8aebf996dd4` |
| GCC 12.2.0 upstream archive SHA-256 | `e549cf9cf3594a00e27b6589d4322d70e0720cdd213f39beb4181e06926230ff` |
| binutils 2.39 Git revision | `f89058434f13382c85b8729464192bc7763d88a4` |

The final root filesystem license manifest identifies the glibc and libgcc source recipes. The following files in the packed USB image matched the corresponding files extracted independently from `libc6_2.36-r0_riscv64.deb` and `libgcc1_12.2.0-r0_riscv64.deb`. The signed OTA contains the same root filesystem. [Root filesystem licenses](rootfs-licenses.txt) · [Application image licenses](app-licenses.txt)

| Packed file | SHA-256 |
| --- | --- |
| `/lib/libc.so.6` | `3798edb4f4735eaeb51de35bc8a916f9f8cb1dfd590c1302b1183abe7b0fb5a7` |
| `/lib/ld-linux-riscv64-lp64d.so.1` | `5baefcb086a563b425a8912c363fa153745d0f44b1df0cd8b6b73b3a6808acbf` |
| `/lib/libgcc_s.so.1` | `a42965d1a497ca55643258d16278aa9b2b424bb82e1e7b12abf741d8577a5b61` |

The staged source assets include a patched source archive and a recipe archive for each runtime provider. The glibc source archive omits the build checkout’s Git metadata. Every other member’s contents, file type, permissions and link target were compared with the original build archive.

`NexusOS-Nano3S-RC12-component-sources.tar` contains 42 individually hashed build inputs, including the project tree, Yocto layers, kernel, OpenSBI, U-Boot and upstream sources for other components with GPL or LGPL license expressions. Its `files.json` identifies each snapshot or archive. The recipe index lists source URLs, checksums, Git revisions and local patch inputs for 79 recipes. `SHA256SUMS.txt` covers both firmware images and all five source assets. [Recipe input index](recipe-inputs.json)
