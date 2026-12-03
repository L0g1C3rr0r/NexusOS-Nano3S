# NexusOS for Avalon Nano 3S

NexusOS is community firmware for the Canaan Avalon Nano 3S. It provides a local dashboard for Wi-Fi setup, pool selection, cooling, power modes, LEDs and signed firmware updates. The RC10 release targets hardware `N_MM1v1_X1` in the `MM319` family.

**Who earns the first shares?** Once connected to the internet, a fresh installation mines Bitcoin for the NexusOS maintainer on Nexus Pool until you save your own pool and worker. A factory reset restores that default. To receive payouts yourself, open **Pools**, enter your pool's host and port and your own payout address or worker, save, then verify accepted shares with your pool. You can change pools while the miner is hashing. The [pool routing guide](POOL-ROUTING-REVIEW.md) lists the exact default.

[RC10 release and available downloads](https://github.com/L0g1C3rr0r/NexusOS-Nano3S/releases/tag/rc10) · [Installation and recovery](FLASHING-AND-RECOVERY.md) · [Wi-Fi setup](CONNECTIVITY-AND-UPDATES.md)

![NexusOS dashboard with example mining data](docs/images/dashboard-preview.png)

## Installing a release

The RC10 release page lists the files available for download. The tagged SDK can be built with the instructions below. For a prebuilt installation, use the matching signed release assets when available.

| Starting point | File | What happens |
| --- | --- | --- |
| Compatible NexusOS installation | `NexusOS-Nano3S-RC10.aup` | Upload from the local dashboard's Upgrade page. The signed update writes the inactive slots and preserves the data partition. |
| First installation or USB recovery | `NexusOS-Nano3S-RC10.kdimg` | Use the K230 USB tool with SPI NAND. A full flash initializes data, including settings and device-specific calibration. Back up your unit first. |

## Pool and miner controls

- Choose a primary and failover pool, or split work among up to four concurrent Stratum connections. In split mode, give every enabled pool a percentage totaling 100. The dashboard shows assigned chips and accepted and rejected shares per pool.
- RC10 shows locally measured hashrate, the rate estimated from accepted shares, and current share difficulty for each pool. Rates use a five-minute window with shorter warm-up after startup. The [split dashboard preview](docs/images/split-preview.png) uses example data.
- Track hashrate, power and temperature over one, five or fifteen minutes. Choose Low, Medium or High, or compare eligible calibrated modes for maximum stable hashrate.
- Set a fan duty floor or temperature target and check actual RPM and ASIC temperature. Front LED settings and the local display remain available during mining.

RC10 has been observed mining on a Nano 3S with two active pools. The published images passed signature, partition, settings-preservation and contents checks. See the [release notes](RELEASE-STATUS.md) for the scope of testing.

## Build and verify

The project is based on [Canaan's SDK at commit 07fe73f](https://github.com/Canaan-Creative/canaan_sdk_for_linux/tree/07fe73fae805007c8d84a268dfbbcb6ed669658f). Clone this repository, then fetch the pinned dependencies on a supported Linux builder with Docker.

```sh
git clone https://github.com/L0g1C3rr0r/NexusOS-Nano3S.git
cd NexusOS-Nano3S
./build.sh setup
```

For a release build, supply your own compatible external signer and its public key. The download verifier and the public release key are included. A separately signed image establishes its own OTA trust chain on USB installation. See the [release build instructions](docs/NEXUS-RELEASE.md), [SDK build guide](docs/BUILD.md) and [test guide](docs/TESTING.md).

Use the [issue tracker](https://github.com/L0g1C3rr0r/NexusOS-Nano3S/issues) for NexusOS feedback. Include the model, release and symptoms. Remove Wi-Fi details, pool credentials, wallet information and serial numbers from logs and screenshots before sharing.

## License and attribution

See [LICENSE](LICENSE), [NOTICE](NOTICE), [third-party licenses](third-party-license/) and [TRADEMARKS.md](TRADEMARKS.md). Individual components retain their stated licenses. Canaan and Avalon are used to identify compatible hardware. NexusOS is independently maintained.
