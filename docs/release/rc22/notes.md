# NexusOS RC22 for Avalon Nano 3S

**Share Pulse** keeps chip speeds and hardware error percentages visible between normal measurements. On a Nano 3S we observed 131 seconds between speed samples. RC21 hid readings after 90 seconds and cleared the history used for slowdown warnings.

The Share Pulse header now shows the age of the latest chip speed sample. After 180 seconds without an update, speeds and error percentages disappear and the dashboard marks the sample as expired. The next valid sample restores them automatically. Slowdown warnings still require two separate measurements.

This dashboard fix leaves mining, pool allocation and cooling unchanged. Use the signed `.aup` under Firmware to retain settings. A full USB flash resets the data partition. After a clean installation or factory reset, the default worker mines for the maintainer until you save your own pool and worker.
