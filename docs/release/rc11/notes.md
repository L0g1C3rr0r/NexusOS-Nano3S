# NexusOS RC11 candidate

- The dashboard checks GitHub for a newer public Nano 3S release and links to its changelog.
- The flasher shows the installed version and the newest published version, including a prerelease label when applicable. It reports **Miner up to date** or names the available installable update. A failed check leaves the installed version visible.
- In **Firmware**, choose **Download and install** to have the miner retrieve the image. Download progress appears in the flasher. The miner checks the release checksum and the existing OTA service verifies the signed image before activating the update.
- The file picker remains available for offline updates. RC10 owners use it once to install a compatible build that includes the GitHub installer.
