# NexusOS RC23 for Avalon Nano 3S

**See all 12 chip speeds in Share Pulse.** Upgrading from RC20 brings measured GH/s for every active chip. Select a chip to see its temperature, voltage, average clock, hardware error percentage and valid nonces. The selection follows the chip across pool changes. Hardware errors and pool rejects are separate counts.

**Fewer false alarms during warmup.** Chip readings appear as measurements arrive. Low-hashrate alerts wait for 15 minutes of miner uptime, then require two consecutive hardware samples below 85% of the active chip median for amber or 65% for red. Reloading the dashboard does not restart warmup. Alerts never change power, fan speed or pool assignments.

**Keep the selected chip open through brief interruptions.** Share Pulse marks the last readings **Reconnecting** for up to 20 seconds after a successful response. The live view resumes automatically. Chip speeds normally refresh about every two minutes. The dashboard shows the sample age and clears speeds and hardware error rates after 180 seconds without a fresh sample.

**Verified on a Nano 3S.** Both pools accepted shares after the OTA update. We observed 517 new accepted shares, zero rejects and both chip rows visible across 857 successful dashboard requests. Two chips that slowed during startup recovered in both post-warmup samples. A separate browser replay of a six-second timeout kept all 12 chips and the selected detail panel visible.

**Updating from RC20?** You can go straight to RC23. In an emulator, the RC20 updater verified all five signed components of the RC23 package. We also verified that the OTA excludes the settings partition.

**Installation.** On NexusOS RC11 or later, open **Firmware → Check for updates → Download and install** or upload `NexusOS-Nano3S-RC23.aup` to keep settings. The full USB `.kdimg` resets the data partition, including device calibration. Back up your unit first. A fresh installation or factory reset mines for the maintainer until you save your own pool and worker. [Installation and recovery](https://github.com/L0g1C3rr0r/NexusOS-Nano3S/blob/main/FLASHING-AND-RECOVERY.md)
