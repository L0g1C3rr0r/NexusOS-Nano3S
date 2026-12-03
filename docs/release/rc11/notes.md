# NexusOS RC11 candidate

Binary downloads are pending vendor source verification. [Runtime source findings and RC11 package manifests](runtime-sources.md)

- The dashboard checks GitHub for a newer public Nano 3S release and links to its changelog.
- The flasher shows the installed version and the newest published version, including a prerelease label when applicable. It reports **Miner up to date** or names the available installable update. A failed check leaves the installed version visible.
- In **Firmware**, choose **Download and install** to have the miner retrieve the image. Download progress appears in the flasher. The miner checks the release checksum and the existing OTA service verifies the signed image before activating the update.
- The file picker remains available for offline updates. RC10 owners use it once to install a compatible build that includes the GitHub installer.

The local RC11 candidate passed the signed USB/OTA comparison and packed-filesystem checks, including the production public key, RC11 flasher assets, HTTPS downloader, CA bundle and saved-settings partition exclusions. All 28 web tests passed, including two run separately in an isolated container. Browser tests covered the version display, prereleases, failed checks, cancellation and install requests using simulated releases. An installation from a published GitHub release on physical hardware remains unverified.
