# NexusOS for Avalon Nano 3S

NexusOS is community firmware for the Canaan Avalon Nano 3S. Its local dashboard lets you check the speed of each of the 12 chips, watch chips find shares, split hashrate across pools, schedule daily pool switches and adjust cooling, power, LEDs and LCD faces. RC23 targets hardware `N_MM1v1_X1` in the `MM319` family.

**Who earns the first shares?** Once connected to the internet, a fresh installation mines Bitcoin for the NexusOS maintainer on Nexus Pool until you save your own pool and worker. A factory reset restores that default. To receive payouts yourself, open **Pools**, enter your pool's host and port and your own payout address or worker, save, then verify accepted shares with your pool. You can change pools while the miner is hashing. The [pool routing guide](POOL-ROUTING-REVIEW.md) lists the exact default.

[RC23 downloads and release notes](https://github.com/L0g1C3rr0r/NexusOS-Nano3S/releases/tag/rc23) · [Installation and recovery](FLASHING-AND-RECOVERY.md) · [Wi-Fi setup](CONNECTIVITY-AND-UPDATES.md)

![RC23 dashboard with six chips on each of two pools, individual speeds in GH/s and chip 10 open for inspection](docs/images/dashboard-preview.png)

The dashboard screenshots use example pools and simulated mining data.

## New in RC23 · See how each chip is running

**Select a chip in Share Pulse** to see its measured hashrate in GH/s, temperature, voltage, average clock, hardware error percentage and valid nonces. The selection follows the chip if it moves to another pool. Hardware errors measure failed chip checks. The pool reports rejected shares separately.

**Spot a sustained slowdown.** Speeds remain visible during the first 15 minutes of mining as measurements arrive. After warmup, Share Pulse compares each chip with the median of all active chips reporting speeds, across pools. With at least three reporting, two consecutive measurements below 85% of the median turn the chip amber. Two below 65% turn it red. These warnings leave miner settings alone.

**Keep your place during a short disconnect.** The dashboard labels the last readings **Reconnecting** and keeps the rows and open chip details for up to 20 seconds after the last good response. Chip speeds normally refresh about every two minutes. The sample age appears above the rows, and speeds and hardware error rates expire after 180 seconds.

## What you can do with NexusOS

**Watch individual chips find shares.** Share Pulse lights the chip that found a pool-confirmed share and traces its path to the pool. A single pool uses one lane. Split mining shows a lane for each active pool with its current chip assignments.

**Mix Stratum V2 and V1 on one miner.** Choose a protocol per pool, including backups and scheduled profiles. For V2, enter the pool’s V2 endpoint and authority public key. NexusOS tries extended channels first and can reconnect for standard jobs automatically. Both modes require version rolling. V2 remains experimental. [Set up a mixed split](docs/STRATUM-V2.md)

Starting with RC15, each configured pool receives the firmware revision (for example, `NexusOS/RC23`) in the standard Stratum client identifier. Miners running the same release send the same identifier. Split mining opens one connection per active pool.

- **Set up over Wi-Fi.** The round LCD shows the setup network, password and browser address. Join from a phone or computer, enter your Wi-Fi details and open the dashboard on your LAN.
- **Mine two chains at once.** Give a solo BTC pool 50% and a solo BCH pool 50%, for example. Split mode assigns chips across up to four simultaneous Stratum pools. Set a percentage for each pool totaling 100%. Alternatively, choose a primary and backup pool. Change the host, port or worker while hashing.
- **Schedule daily pool switches.** Set up to eight times in the miner’s time zone. For example, mine BTC during the day, switch to a 50/50 BTC/BCH split at 20:00, and return to BTC at 08:00. The schedule runs with the browser closed and survives dashboard firmware updates.
- **Track your best shares.** Each active pool shows the highest difficulty the miner has verified on that connection. The dashboard also keeps a lifetime best across pools, reboots and dashboard updates, starting with RC16. Large records use compact units such as **2.45 G** or **1.2 T**. Hover to see the full difficulty.
- **See where the work goes.** Each pool row shows its role or split percentage, chip count, miner-side and pool-accepted hashrate, current share difficulty, accepted and rejected shares, and time since the last share. The rates cover five minutes and can diverge while a pool waits for shares.
- **See how fast the miner ramps up.** Follow live hashrate, power and temperature over one, five or fifteen minutes. Compare this boot with the previous one by hashrate, ASIC clock or power.
- **Tune within the miner's limits.** Choose Low, Medium or High. The tuning comparison tests eligible calibrated power profiles for the fastest stable hashrate. Set a fan duty floor or a target temperature and watch the actual fan RPM and ASIC temperature.
- **Adjust the front panel.** Choose LED color, brightness and effects including steady, blink, breathe and color cycle. Dark mode turns off the LEDs and LCD.
- **Track efficiency and cooling.** See energy use in joules per terahash, board temperature and the hottest ASIC. Cooling history plots the ASIC temperature against your target and fan duty. Under **Settings**, choose the miner's time zone and change the dashboard password.
- **Keep settings through upgrades.** Upload a signed OTA from the local dashboard. The updater writes the inactive firmware slots and preserves the data partition.

### Pool records and daily switches

In this 50/50 split, six chips mine BTC over V2 and six mine BCH over V1. The best shares this session are **2.45 G** and **935 M**. The miner’s lifetime best across pools is **1.2 T**.

![BTC on V2 and BCH on V1 with their five-minute hashrates, assigned share difficulties, session records and accepted shares](docs/images/split-preview.png)

This daily schedule sends all chips to BTC at **08:00** and restores the **50/50 BTC/BCH split at 20:00**, using the miner’s local time.

![Daily pool schedule with a BTC primary at 08:00 and an equal BTC and BCH split at 20:00](docs/images/schedule-preview.png)

### Dashboard firmware updates

On RC11 and later, open **Firmware → Check for updates** to see the installed version, latest GitHub release and changelog. Choose **Download and install** to start the update. [GitHub update instructions](FLASHING-AND-RECOVERY.md)

<details>
<summary>Preview the GitHub flasher with an example release</summary>

![Flasher showing RC11 installed, an example RC12 release, its changes and the install button](docs/images/github-flasher-preview.png)

</details>

**RC23 hardware check.** After the OTA update, a Nano 3S mining across two pools recorded 517 new accepted shares and zero rejects during observation. Both rows and the selected chip stayed visible across 857 successful dashboard requests. We tested reconnection separately by replaying a six-second timeout in a browser.

## Customize the round LCD

Choose Pool Split (measured five-minute rate and last accepted share per pool), Cooling (hottest ASIC, target and fan RPM), Nexus Clock (local time and total hashrate), or Solo Best (highest locally verified share difficulty per pool). A short press of the screen button advances to the next enabled face. With three or four pools, the pool faces alternate between pairs every six seconds. Under **Miner settings → LCD faces**, preview the layouts, choose a startup face and set the button order.

**Pools → Coin ticker** defaults to Auto. Dedicated endpoints for BTC, BCH and DGB have built-in labels. The miner also recognizes explicit currency names in compatible pools’ optional Stratum `mining.set_goal` messages. A manual ticker takes priority. An unidentified pool appears by slot number. The clock and pool screens work with the dashboard closed.

Choose a JPEG, PNG or WebP under **Miner settings → LCD faces → Wallpaper photo**. Preview the center crop and select **Apply photo** to save it on the miner. The photo stays on the settings partition across reboots and dashboard updates. Enable **Wallpaper** in the button cycle to see it, or select it as the startup face. **Use Nexus logo** restores the default.

## Build and verify

Use the signed `.aup` for a dashboard update or the `.kdimg` for first installation and USB recovery. A full USB flash initializes settings and device-specific calibration. Back up your unit before using it. [Installation and recovery](FLASHING-AND-RECOVERY.md)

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
