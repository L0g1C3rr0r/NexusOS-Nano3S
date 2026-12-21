# NexusOS RC23 for Avalon Nano 3S

Share Pulse keeps the chip rows and selected chip open through brief dashboard interruptions. **Reconnecting** marks the last readings for up to 20 seconds from the last successful update. New data restores the live view automatically. Chip speeds and hardware error percentages still expire after 180 seconds.

During the first 15 minutes of miner uptime, Share Pulse shows chip readings while it pauses low-hashrate alerts. A slowdown warning requires two distinct hardware samples taken after warmup. Reloading the page does not restart the miner's warmup period.

This dashboard update leaves mining, pool allocation, cooling and hardware protections unchanged. Upload the signed `.aup` under **Firmware** to retain settings. A full USB flash resets the data partition. After a clean installation or factory reset, the default worker mines for the maintainer until you save your own pool and worker.
