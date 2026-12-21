# NexusOS RC24 for Avalon Nano 3S

**Share Pulse adds up the chips in each lane.** Hardware hashrate uses the latest measured speeds of the chips currently assigned to that pool. The miner now reports chip counters and the board total together at the end of each measurement. The dashboard adds the full readings before rounding, so the displayed chip and pool totals can differ slightly.

**Compare target and measured splits.** Each split pool shows its configured percentage beside its share of the measured hashrate across all 12 chips. These percentages describe the latest chip speeds under the current assignments. They can differ from the target because chip speeds vary and pools receive whole chips.

**Read hardware and share estimates separately.** Mining pools shows hardware speed, the five-minute estimate from locally found shares and the five-minute estimate from pool-accepted shares. Both estimates can fluctuate with share timing and difficulty. A dash means a reading is unavailable. If a chip speed is missing or expired, its pool total and the measured split percentages wait for fresh data.

This dashboard update leaves chip assignments, mining, power and cooling unchanged. Upload the signed `NexusOS-Nano3S-RC24.aup` under **Firmware** to keep settings. A full USB flash resets the data partition. A fresh installation or factory reset mines for the maintainer until you save your own pool and worker.
