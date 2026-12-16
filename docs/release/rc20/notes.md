# NexusOS RC20 for Avalon Nano 3S

**Standard Stratum V2 channels.** Select Stratum V2 · Noise for a pool and enter its V2 endpoint and authority public key. RC20 tries extended channels first and can reconnect for standard jobs if needed. Each attempt authenticates the server. Your V1 and V2 pools can still mine together.

**Compatibility.** Both V2 modes require version rolling. Check the miner log for the channel type and verify fresh share acceptances. A standard job supplies the Merkle root directly, so it does not provide a coinbase for block height detection. V2 remains experimental.

**Verified on a Nano 3S.** RC20 preserved a 50/50 BTC V2 and BCH V1 split across the OTA. Both pools accepted fresh shares. A temporary local standard-only server independently verified 25 distinct proofs, including 22 after a difficulty change. Third-party standard-only services still need testing.

**Removing a V2 pool?** Clear the row while it is still set to V2 and bring the remaining allocations back to 100% before saving. [Setup and compatibility](https://github.com/L0g1C3rr0r/NexusOS-Nano3S/blob/main/docs/STRATUM-V2.md)

**Installation.** Open **Firmware → Check for updates → Download and install** or upload `NexusOS-Nano3S-RC20.aup` manually to retain settings. The full USB `.kdimg` resets the data partition. On a fresh installation or factory reset, the default worker mines for the maintainer until you save your own pool and worker.
