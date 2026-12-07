# NexusOS RC17 for Avalon Nano 3S

**Share difficulty records.** Each active pool shows the highest share difficulty the miner has verified during its current Stratum connection. The lifetime best tracks the highest recorded difficulty across all pools and survives reboots and dashboard upgrades. Tracking starts when the miner first runs RC16 or later. RC17 displays 2,450,000,000 as **2.45 G** and 1,200,000,000,000 as **1.2 T**. Hover over either record to read the full value.

**Daily pool schedules.** If you’re upgrading from RC15, RC17 also adds up to eight daily switches. Under **Pools**, configure a primary and backup or a percentage split, choose a time in the miner’s time zone, and select **Schedule these pools**. For example, schedule a 50/50 split for 20:00 and a return to your primary pool at 08:00. The miner runs the schedule with the browser closed and catches up to the most recent due switch after a reboot.

**Hardware check.** A Nano 3S owner installed RC17 and confirmed both accepted shares after the upgrade and the compact best-share display.

**Install.** On RC11 or later, open **Firmware → Check for updates → Download and install**. For a manual dashboard update, upload `NexusOS-Nano3S-RC17.aup`. The OTA preserves existing lifetime records, pool settings and schedules. The `.kdimg` file is for full USB recovery and resets the data partition.
