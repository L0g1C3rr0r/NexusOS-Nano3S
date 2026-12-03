# Home Assistant MQTT discovery for NexusOS

Run the optional bridge on an always-on computer on the same LAN as the miner and your MQTT broker. It reads the HTTPS dashboard every ten seconds and publishes hashrate, hottest ASIC temperature, fan speed, power and connectivity. Home Assistant creates one device for the miner. Mining and dashboard updates run independently of the bridge.

Enable the MQTT integration in Home Assistant and connect it to your broker. In this directory on the bridge host, install the Python dependencies in a virtual environment.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
```

Set the following environment variables for the bridge process. Enter credentials through the host's private environment or secret manager. Use the SHA-256 fingerprint from the miner certificate you verified in your browser. The HTTP dashboard requires no miner password for these measurements.

| Variable | Value |
| --- | --- |
| MINER_URL | HTTPS origin of the miner, such as `https://192.0.2.10` |
| MINER_ID | A unique stable name, such as `nano3s_office` |
| MINER_CERT_SHA256 | SHA-256 certificate fingerprint, with or without colon separators |
| MQTT_HOST | Hostname of your MQTT broker |
| MQTT_PORT | Optional. Defaults to 8883 for TLS |
| MQTT_USERNAME, MQTT_PASSWORD | Credentials for your broker when required |
| MQTT_CA_FILE | Optional private CA certificate for your broker |
| MQTT_TLS | Defaults to 1. Set to 0 only for an intentionally unencrypted broker on your trusted LAN. The default port then becomes 1883 |

Start the bridge with `.venv/bin/python nexus_mqtt.py`. The broker account needs publish access to `nexusos/<MINER_ID>/#` and its Home Assistant discovery topics under `homeassistant/sensor/nexusos_<MINER_ID>/#` and `homeassistant/binary_sensor/nexusos_<MINER_ID>/#`, plus subscribe access to `homeassistant/status`. Each device uses its own ID so several miners can share a broker.

The Online entity turns off if the miner cannot be read or its uptime stops advancing for 30 seconds. The broker also marks it offline when the bridge disconnects. A missing temperature or fan reading is shown as unknown. For a fan alarm, combine zero RPM with positive hashrate. The bridge publishes only the four measurements, connectivity and device metadata.

[Home Assistant MQTT discovery](https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery) · [Eclipse Paho MQTT client](https://eclipse.dev/paho/files/paho.mqtt.python/html/client.html)
