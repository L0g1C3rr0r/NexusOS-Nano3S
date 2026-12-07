# NexusOS RC16 for Avalon Nano 3S

**Daily pool switches.** On **Pools**, configure a primary and backup or set split percentages totaling 100%. Choose a miner-local time under **Daily pool schedule** and select **Schedule these pools**. For example, schedule a 60/40 BTC/BCH split at 20:00 and your primary pool at 08:00. Saving a time leaves the current mining session running. Saving the same time replaces its plan. You can list and remove up to eight daily switches.

The miner runs the schedule with the browser closed and uses the time zone selected in **Settings**. After a reboot it applies the most recent due switch. A manual pool change stays in effect until the next scheduled switch.

**Share difficulty records.** Each active pool row shows the highest locally verified share difficulty from its current Stratum connection. Reconnecting starts a new session record. The dashboard also shows the miner’s highest recorded difficulty across all pools. Tracking starts with RC16. The miner checkpoints new records to the settings partition, which retains both the lifetime record and daily schedules through dashboard firmware updates. A full USB recovery or data reset can erase them.
