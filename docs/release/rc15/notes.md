# NexusOS RC15 for Avalon Nano 3S

Pools can now distinguish NexusOS firmware versions. RC15 sends `NexusOS/RC15` when subscribing to a Stratum pool and when a pool asks for the client version. This applies to primary, failover and split connections. The identifier contains only the firmware name and release number.

**Verified on a Nano 3S.** After the RC15 upgrade, the miner reported fresh accepted shares on both sides of a BTC/BCH split. Nexus Pool independently confirmed one RC15 connection with accepted work on its Bitcoin listener and one on its Bitcoin Cash listener.

On RC11 and later, open **Firmware → Check for updates → Download and install** to upgrade from GitHub.

For a manual dashboard upgrade, select `NexusOS-Nano3S-RC15.aup` under **Firmware** and keep power connected through reboot. The dashboard update preserves your settings. The `.kdimg` image is for USB recovery and restores factory settings.
