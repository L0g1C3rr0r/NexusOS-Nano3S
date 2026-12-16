# NexusOS RC19 for Avalon Nano 3S

**Run Stratum V2 and V1 together.** Choose a protocol per pool in split mining, primary and backup configurations, and daily schedules. The dashboard shows each pool’s protocol. Existing profiles stay on V1.

**Trying V2?** RC19 supports experimental Noise-authenticated extended mining channels with version rolling. Get the V2 port and authority public key from your pool operator. Saving a V2 row resets its V1 password to `x`. Re-enter any custom password if you return to V1. [Setup and compatibility](https://github.com/L0g1C3rr0r/NexusOS-Nano3S/blob/main/docs/STRATUM-V2.md)

**Tested on a Nano 3S.** After the OTA, both saved V1 pools accepted shares. We switched BTC to a private V2 pilot without rebooting and kept BCH on V1. With six chips each, both pools accepted new shares with zero rejects during the test. The pilot requires separate access.

**Update from RC18.** Open **Firmware → Check for updates → Download and install** or upload `NexusOS-Nano3S-RC19.aup` manually. The signed OTA preserves settings. The USB recovery image (`.kdimg`) resets the data partition.

**First installation or factory reset?** The default worker mines for the maintainer until you save your own pool and worker.
