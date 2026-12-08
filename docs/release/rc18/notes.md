# NexusOS RC18 for Avalon Nano 3S

**Share Pulse** shows which chip found each accepted share. On the dashboard, find it above **Mining pools**. Each active pool has a lane showing its assigned chips, five-minute local hashrate and accepted share count. With one pool, all enumerated chips appear together. With split mining, the lanes follow the actual chip assignments across up to four pools.

When a pool confirms a share, its chip lights up and a pulse follows the line to that pool. The dashboard can show the last eight acceptances per pool between refreshes. A lost chip attribution leaves the chip unhighlighted. Reduced-motion preferences keep the highlight and chip number visible without animation.

**Install from RC17.** Open **Firmware → Check for updates → Download and install**. For a manual dashboard update, upload `NexusOS-Nano3S-RC18.aup`. The signed OTA preserves pool settings, schedules and the lifetime share record. The `.kdimg` is a full USB recovery image and resets the data partition.

**Verification.** All 222 miner core, management and web host tests passed, including four concurrent pools returning shares to their originating chips. Browser checks covered single-pool and split layouts, reduced motion, and phone widths down to 320 pixels. Physical-miner validation of Share Pulse is pending.
