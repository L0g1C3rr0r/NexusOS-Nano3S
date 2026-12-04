# NexusOS RC13 candidate for Avalon Nano 3S

RC13 adds four faces to the round LCD. Open **Miner settings → LCD faces** to preview the faces, choose which ones to show, arrange their order and pick the startup face. A short press of the miner’s screen button cycles through the enabled faces.

| Face | Readings |
| --- | --- |
| Nexus Clock | Local time and total miner hashrate |
| Pool Split | Five-minute hashrate and last accepted share per pool |
| Cooling | Hottest ASIC temperature, target temperature and fan speed |
| Solo Best | Highest locally verified share difficulty per pool since boot |

With three or four pools, the pool faces rotate between pairs every six seconds. **Pools → Coin ticker → Auto** recognizes selected BTC, BCH and DGB endpoints and reads currency names from compatible pools’ Stratum messages. Enter a ticker to override the label. An unidentified pool uses its pool number.

For an upgrade from RC12, upload the signed `.aup` on the **Firmware** page and keep the miner powered through reboot. OTA preserves the settings partition. The `.kdimg` is for full USB recovery and writes factory settings.

## Candidate verification

The candidate was built from commit `294c108f2f2fd0256c7c57d564f65716a5331922` for `N_MM1v1_X1` / `MM319`. Verification covered all 15 USB partitions, the OTA signature and all five OTA components. The dashboard assets matched the source, and all four miner and dashboard executables matched their build outputs. The C908 emulator resolved each executable’s shared libraries using the candidate root filesystem.

The packed C library, dynamic loader and GCC runtime matched the files extracted from this build’s packages. The build produced the same runtime source archives and image license manifests as RC12. The RC13 component source bundle includes the updated firmware snapshot and hashes for all 42 inputs. [Runtime source record](../rc12/runtime-sources.md) · [Root filesystem licenses](../rc12/rootfs-licenses.txt) · [Application licenses](../rc12/app-licenses.txt)

A Nano 3S upgraded from RC12 to RC13, reconnected to the LAN and resumed split mining. Both active pools accepted fresh shares. The owner saw familiar LCD screens briefly before the new faces appeared. The exact startup sequence, physical button order and saved startup face on a subsequent boot still need confirmation.
