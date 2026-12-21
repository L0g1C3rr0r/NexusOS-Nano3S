# NexusOS RC24 for Avalon Nano 3S

Share Pulse now shows hardware hashrate for each pool. RC24 adds up the speeds of the chips assigned to each lane and updates the chip counters and board total together. The pool totals match the headline within display rounding.

Compare your target and measured percentages in Share Pulse and Mining pools. A 50/50 target gives each pool six chips. Small differences in chip speed can put one pool slightly above 50% and the other slightly below.

Mining pools separates hardware speed from two five-minute estimates based on locally found shares and pool-accepted shares. If a chip speed is missing or expired, its pool total and the measured percentages show a dash until fresh data arrives.

Verified on a Nano 3S after OTA installation. BTC accepted 260 new shares and BCH accepted 267, with zero rejects during observation. Both dashboard sections matched the chip readings across eight measurements. The final post-warmup split was 50.13% BTC and 49.87% BCH at 6.54 TH/s. These are results from one miner.

RC24 leaves chip assignments, mining, power and cooling controls unchanged. To keep settings, open Firmware → Check for updates → Download and install, or upload NexusOS-Nano3S-RC24.aup manually. A full USB flash resets the data partition, including device calibration. Back up your unit first. A fresh installation or factory reset mines for the maintainer until you save your own pool and worker.
