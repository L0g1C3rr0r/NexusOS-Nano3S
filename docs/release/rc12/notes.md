# NexusOS RC12 candidate for Avalon Nano 3S

**Hardware test candidate for Nano 3S (`N_MM1v1_X1` / `MM319`).** A Nano 3S owner successfully upgraded from RC11 to RC12 using the dashboard’s GitHub updater. Confirmation of fresh accepted shares after the upgrade is pending.

From RC11, open **Firmware → Check for updates**, review the changelog and select **Download and install**. Keep power connected through the reboot. Reopen the dashboard and check the installed version, saved pools, fan RPM, ASIC temperature and fresh accepted shares.

RC12 builds the miner’s C library, dynamic loader and GCC runtime from pinned source. The release files include the patched library sources, Yocto recipes and checksums. [Runtime source record](runtime-sources.md)

Owners coming from RC10 gain GitHub update checks on the dashboard. The Firmware page shows the installed version, the latest published release and its changelog. On a compatible public release, **Download and install** retrieves the signed OTA directly on the miner. RC10 owners can use the file picker for the initial upgrade.

Use the `.aup` file for a dashboard upgrade. Its partition table excludes the settings volume, where the miner stores Wi-Fi and pool configuration. The `.kdimg` file is a full USB recovery image and includes a factory settings volume.

The signed USB/OTA comparison, packed-filesystem checks and C908 userspace emulation checks passed. The Nano 3S voltage-control regression test passed.
