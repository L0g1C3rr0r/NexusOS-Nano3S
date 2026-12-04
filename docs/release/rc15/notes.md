# NexusOS RC15 for Avalon Nano 3S

Pools can now distinguish NexusOS firmware versions. RC15 sends `NexusOS/RC15` when subscribing to a Stratum pool and when a pool asks for the client version. This applies to primary, failover and split connections. The identifier contains only the firmware name and release number.

For a manual dashboard upgrade, select `NexusOS-Nano3S-RC15.aup` under **Firmware** and keep power connected through reboot. The dashboard update preserves your settings. The `.kdimg` image is for USB recovery and restores factory settings.
