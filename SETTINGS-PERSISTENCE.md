# Settings across updates

A signed NexusOS dashboard upgrade writes inactive firmware slots. RC10's verified write ranges exclude the NAND data volume, which contains Wi-Fi, dashboard credentials, pool configuration, power and LED settings and per-unit calibration. After reboot, verify the active worker and controls.

A full USB installation initializes the data volume. Factory reset restores the bundled pool and maintainer payout worker. Preserve original device data separately before USB installation. [Installation and recovery](FLASHING-AND-RECOVERY.md)
