# RC10 component sources

The root and application license manifests identify the installed packages. The table lists their recipes and source inputs. All three boot and kernel submodule commits are pinned in the release Git tree. The SDK fetches the [XuanTie layers](https://github.com/XUANTIE-RV/xuantie-yocto/tree/0ff6ba270ee1838da932d20c7e20352d15e984a0) and applies the patches in this repository.

| Recipe | Package version | Source input |
| --- | --- | --- |
| `attr` | 2.5.1 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `avalon-miner` | 1.0 | [apps/miner](../../../apps/miner) |
| `base-files` | 3.0.14 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `base-passwd` | 3.5.52 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `bluez5` | 5.65 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `busybox` | 1.35.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `busybox-inittab` | 1.35.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `chrony` | 4.3 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `civetweb` | 1.16+gitAUTOINC+d110e8731c | [Upstream](https://github.com/civetweb/civetweb.git) at `d110e8731c6aa0fcd04504deb449bdb773cfb9da` |
| `dbus` | 1.14.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `ethtool` | 6.6 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `eudev` | 3.2.11 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `evtest` | 1.35 | [Upstream](https://gitlab.freedesktop.org/libevdev/evtest.git) at `da347a8f88d2e5729dd12d61ee9743f902065b55` |
| `expat` | 2.4.9 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `fb-test` | 1.1.0 | [Upstream](https://github.com/ponty/fb-test-app.git) at `063ec650960c2d79ac51f5c5f026cb05343a33e2` |
| `glib-2.0` | 2.72.3 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `glibc-external` | 2.38 | XuanTie 900 GCC Linux/glibc toolchain V3.4.1, build B-20260514. External toolchain recipes select the runtime. |
| `glibc-locale` | 2.36 | XuanTie 900 GCC Linux/glibc toolchain V3.4.1, build B-20260514. External toolchain recipes select the runtime. |
| `i2c-tools` | 4.3 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `init-ifupdown` | 1.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `init-system-helpers` | 1.64 | [Upstream](https://salsa.debian.org/debian/init-system-helpers.git) at `c440893051406c11f0a315058939657d5937be4f` |
| `initscripts` | 1.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `iperf3` | 3.12 | [Upstream](https://github.com/esnet/iperf.git) at `e61aaf8c95df956cefbc54fab7b3d78914664180` |
| `iw` | 5.19 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `kmod` | 30 | [Upstream](https://git.kernel.org/pub/scm/utils/kernel/kmod/kmod.git) at `5d46434a63ae0160150a0efdde1914873697e273` |
| `libbsd` | 0.11.6 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libffi` | 3.4.2 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libgcc-external` | 14.3.0 | XuanTie 900 GCC Linux/glibc toolchain V3.4.1, build B-20260514. External toolchain recipes select the runtime. |
| `libgpiod` | 1.6.3 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libmd` | 1.0.4 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libmnl` | 1.0.5 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libnl` | 3.7.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libpam` | 1.5.2 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libpcap` | 1.10.1 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libpcre` | 8.45 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libubootenv` | 0.3.6 | [Upstream](https://github.com/sbabic/libubootenv) at `5507339628b5caf244e1ff9d58cb3fa534b16beb` |
| `libxcrypt` | 4.4.28 | [Upstream](https://github.com/besser82/libxcrypt.git) at `50cf2b6dd4fdf04309445f2eec8de7051d953abf` |
| `libxml2` | 2.9.14 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `libyaml` | 0.2.5 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `linux-k230` | 6.6.36+gitAUTOINC+7d4e1f444f | [os/linux](../../../os/linux) |
| `lsof` | 4.95.0 | [Upstream](https://github.com/lsof-org/lsof) at `67d8c828e7bdc01ba93f8ff79765dd424da0c9d7` |
| `lvgl` | 9.2.2 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `lzo` | 2.10 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `memtester` | 4.5.1 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `miner-web` | 0.1 | [apps/miner-web](../../../apps/miner-web) |
| `modutils-initscripts` | 1.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `mtd-utils` | 2.1.4 | [Upstream](https://git.infradead.org/mtd-utils.git) at `c7f1bfa44a84d02061787e2f6093df5cc40b9f5c` |
| `ncurses` | 6.3+20220423 | [Upstream](https://github.com/mirror/ncurses.git) at `20db1fb41ec91cd8a1f528e770362092c5403378` |
| `netbase` | 6.3 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `opensbi` | See pinned revision | [bootloader/opensbi](../../../bootloader/opensbi) |
| `openssl` | 3.5.9 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `opkg-utils` | 0.5.0 | [Upstream](https://git.yoctoproject.org/opkg-utils) at `9239541f14a2529b9d01c0a253ab11afa2822dab` |
| `os-release` | 1.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `packagegroup-canaan-debug` | 1.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `packagegroup-core-boot` | 1.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `procps` | 3.3.17 | [Upstream](https://gitlab.com/procps-ng/procps.git) at `19a508ea121c0c4ac6d0224575a036de745eaaf8` |
| `rtl8723d-bt-fw` | 1.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `rtl8723du` | 1.0 | [Upstream](https://github.com/lwfinger/rtl8723du.git) at `ae03b0861351f72808405ddda80e8aab105bcfce` |
| `run-postinsts` | 1.0 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `shadow` | 4.14.3 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `shadow-securetty` | 4.6 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `shared-mime-info` | 2.2 | [Upstream](https://gitlab.freedesktop.org/xdg/shared-mime-info.git) at `13695c7225c2f525a435e72739c33ac32bbfbbb9` |
| `spitools` | 1.0.2 | [Upstream](https://github.com/cpb-/spi-tools.git) at `1748e092425a4a0ff693aa347062a57fc1ffdd00` |
| `strace` | 6.15 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `tcpdump` | 4.99.1 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `tzdata` | 2022d | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `u-boot` | See pinned revision | [bootloader/u-boot](../../../bootloader/u-boot) |
| `update-rc.d` | 0.8 | [Upstream](https://git.yoctoproject.org/update-rc.d) at `8636cf478d426b568c1be11dbd9346f67e03adac` |
| `util-linux` | 2.38.1 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `util-linux-libuuid` | 2.38.1 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `wpa-supplicant` | 2.10 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `xz` | 5.2.6 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
| `zlib` | 1.2.13 | See the named recipe in the pinned Yocto layers or the SDK product layers. |
