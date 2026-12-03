# RC10 release notes

RC10 adds two five-minute hashrate measurements and the active job's share difficulty to each pool row. Local hashrate estimates the work the miner verifies for that pool. Accepted hashrate weights successful submissions by the difficulty assigned to each job. A change in pool difficulty can change share frequency. Small share counts make short-window rates uneven even when both pools have the same number of chips.

**Hardware observations.** A Nano 3S running NexusOS returned accepted shares on three concurrent connections in RC09. On RC10, two pools with a 50/50 split each had six assigned chips, recent accepted shares and live difficulty readings. Four concurrent sessions and fractional chip allocations were exercised in host tests. Long-duration performance and recovery across different hardware revisions need separate validation.

**Package verification.** The RC10 build passed 220 host tests and offline desktop and phone dashboard checks. The release checker verified 15 USB partitions, five signed OTA components, the target identifiers and exclusion of persistent data from OTA writes. The packaged firmware was checked for the public signing key, factory Wi-Fi and pool settings and locked root account. Release screenshots use synthetic workers and telemetry.

**New installations.** Mining starts with the maintainer's payout worker as soon as the miner is online. Configure your own payout destination under **Pools**. [First-run pool details](POOL-ROUTING-REVIEW.md)
