# Connecting a Nexus Nano 3S

Use the miner LCD for first setup and its LAN address for later changes.

## First connection

1. Install the Wi-Fi receiver and power up. When the miner has no saved network,
   its LCD shows a network named `Nexus-xxxx`, a temporary Wi-Fi password and
   the setup address.
2. Join that network with a phone or computer. Stay connected if the operating
   system reports no internet. Open `http://192.168.4.1/` in a browser.
3. Enter the exact name and password of a 2.4 GHz WPA2-Personal home network.
   On a new installation, choose a separate dashboard password. Use 12–64
   printable ASCII characters and omit commas.
4. Submit, then reconnect the phone or computer to the home network. The miner
   tests the selected network and obtains a new DHCP address before saving it.
   On first-run failure it opens a fresh hotspot. Read the new password from
   the LCD.
5. Find the miner's LAN address on its summary screen. TP2 cycles the regular
   screens. Open `https://<miner-LAN-IP>/` and sign in as `admin` with the
   dashboard password you chose.

## Change Wi-Fi after setup

With the Wi-Fi receiver installed, briefly tap TP1. The LCD prompts for a
restart. A second short tap before restart cancels the request. Restart the
miner normally after any firmware update has finished. On the next startup,
join the hotspot displayed on the LCD and enter the new network details.
An owner with an existing dashboard password only enters Wi-Fi details.

The request applies once. A short TP1 tap during the change window, expiry
of the five-minute window, or a failed association or lease returns the miner
to its saved configuration. The previous Wi-Fi profile stays on disk until a
new network passes the association and address checks. A long TP1 hold invokes
the vendor factory recovery function.

## Live performance and pool changes

The dashboard charts the last one, five or fifteen minutes observed in the open tab. Select a metric to switch between hashrate, power, efficiency and hottest ASIC. Markers identify changes of pool, worker or power mode. A gap shows when the dashboard lost samples.

After saving a pool, choose **View active worker and shares**. Watch for **Worker authorized**, then **First share accepted**. The last-share age uses the current connection and resets on reconnect. For longer-term monitoring, the optional [Home Assistant MQTT bridge](integrations/home-assistant/README.md) runs on a LAN host.

## Dashboard updates

Open the dashboard on the home LAN, sign in, open Upgrade and upload the
matching Nexus Nano 3S `.aup`. The updater checks the signature, device identifiers
and payloads and commits the boot-slot selection after a successful upload.
Keep power connected until the miner has restarted. Reconnect to the LAN
dashboard and verify the installed version, pool worker and saved controls.

The USB image and OTA file have separate purposes. The USB image initializes
the NAND data volume. OTA leaves that volume in place. See
[installation and recovery](FLASHING-AND-RECOVERY.md).
