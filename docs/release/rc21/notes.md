# NexusOS RC21 for Avalon Nano 3S

**Share Pulse now shows GH/s for each chip.** Select a chip to inspect its measured speed, temperature, voltage, average clock, hardware error percentage and valid nonce count. The selection follows the physical chip across pool assignments. Press Escape or select the same chip again to close the details.

**How to read it.** Chip speed comes from hardware counters. The average clock weights each frequency by the number of cores using it. Hardware errors count failed speed checks. Valid nonces are local results and may never reach the pool's share difficulty. The pool rate uses a separate five-minute window, so it can differ from the sum of the latest chip readings.

**Slow chip warnings.** With at least three active chips reporting speed, the dashboard compares each one with the median across all active pools. Two measured windows below 85% of the median trigger amber. Two below 65% trigger red. These indicators are informational and never change power, fan speed or pool assignments. A dash indicates unavailable data, including speed samples older than 90 seconds.

**Installation.** Use the signed `.aup` under Firmware to retain settings. A full USB `.kdimg` flash resets the data partition. After a clean installation or factory reset, mining defaults to the maintainer's worker until you save your own pool and worker.
