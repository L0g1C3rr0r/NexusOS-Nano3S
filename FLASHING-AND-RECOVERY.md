# Install or recover NexusOS RC10

Check the model before downloading. This build targets the **Avalon Nano 3S**, hardware `N_MM1v1_X1`, family `MM319`, using the SDK's non-secure K230 boot format. Check compatibility with your boot policy and keep a known-working recovery image. A full USB flash initializes the NAND data volume. Preserve any device-specific calibration and settings with a supported backup procedure before writing.

## Upgrade an existing NexusOS miner

1. Download `NexusOS-Nano3S-RC10.aup` and `SHA256SUMS.txt` from [RC10](https://github.com/L0g1C3rr0r/NexusOS-Nano3S/releases/tag/rc10). Compare the file hash with the manifest. On Windows use `Get-FileHash .\NexusOS-Nano3S-RC10.aup -Algorithm SHA256`.
2. On the same LAN, sign in to the miner's HTTPS dashboard. Open **Upgrade**, choose the AUP and upload. Leave the miner powered through verification, writing and reboot.
3. Reconnect to the dashboard, check the firmware revision and wait for an accepted share. Check the saved worker, cooling settings and Wi-Fi. An ordinary OTA preserves the data volume.

## First installation or recovery by USB

1. Download the RC10 `.kdimg` and verify its SHA-256 against the release manifest. It is already decompressed. Review [Canaan's Nano 3S cable and burn-mode instructions](https://github.com/Canaan-Creative/Avalon_Nano3s#31-flash-image).
2. Open the K230BurningTool for Windows. Select the RC10 image, **SPI NAND** and the complete partition set. Power off the miner, remove the Wi-Fi receiver and use the data cable and USB port specified by Canaan.
3. Hold the recessed BOOT button while applying power. Confirm the tool sees the intended miner in burn mode before starting the write. Leave USB and power connected until **Downloading Completed**.
4. Power down, disconnect the PC cable, reinstall the Wi-Fi receiver and start normally. Join the temporary network shown on the LCD and follow [first-time Wi-Fi setup](CONNECTIVITY-AND-UPDATES.md).
5. A new installation defaults to the maintainer's Bitcoin payout worker. Open **Pools** and enter your payout details to mine for yourself. Verify accepted shares on your pool.

If the miner fails to boot, use a compatible known-working image and the manufacturer's USB recovery procedure. Restoring firmware can still require restoring the device's own data separately.
