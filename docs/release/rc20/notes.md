# NexusOS RC20 for Avalon Nano 3S

**Standard Stratum V2 channels.** Select Stratum V2 · Noise for a pool and enter its V2 endpoint and authority public key. RC20 tries extended channels first and can reconnect for standard jobs if needed. Each attempt authenticates the server. Your V1 and V2 pools can still mine together.

**Compatibility.** Both V2 modes require version rolling. Check the miner log for the channel type and verify fresh share acceptances. A standard job supplies the Merkle root directly, so it does not provide a coinbase for block height detection. V2 remains experimental.

**Testing.** Standard channels have been tested with a local encrypted pool and an emulated RISC-V client. A standard-only pool on a physical Nano 3S still needs verification.

**Installation.** Upload the signed `.aup` through Firmware to retain settings. The full USB `.kdimg` resets the data partition. On a fresh installation or factory reset, the default worker mines for the maintainer until you save your own pool and worker.
