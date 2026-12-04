# NexusOS RC14 wallpaper update for Avalon Nano 3S

**Upgrading from the previous public release, RC12?** RC14 also includes Nexus Clock with total hashrate, Cooling, Pool Split and Solo Best. In **Miner settings → LCD faces**, choose a startup face, arrange the button cycle, and disable any original faces you want to skip. Pool faces recognize supported coin tickers and accept a manual label in **Pools**.

Open **Miner settings → LCD faces → Wallpaper photo** to choose a JPEG, PNG or WebP. Check the round preview and select **Apply photo**. The browser crops the center to 240 × 240 and sends the pixels to your miner. The original file and its metadata stay in your browser.

Enable **Wallpaper** in the button cycle and select **Save LCD settings**. You can also choose it as the startup face. When you return to the dashboard, the preview shows the photo stored on the miner. Select **Use Nexus logo** to restore the default. Both actions apply while mining.

On RC11 and later, open **Firmware → Check for updates → Download and install**. For a manual dashboard upgrade, select `NexusOS-Nano3S-RC14.aup`. Keep power connected through reboot. The settings partition holds the wallpaper, Wi-Fi and pool settings across dashboard updates. The `.kdimg` is for full USB recovery and writes factory settings.

## Nano 3S hardware check

The owner reported normal operation after installing RC14. The dashboard confirmed firmware build `8764f7c9` and fresh accepted shares on both active split pools. Both pools reported zero rejected shares at the time of the check.
