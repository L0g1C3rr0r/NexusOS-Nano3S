#!/usr/bin/env python3
"""Publish selected NexusOS dashboard measurements to Home Assistant MQTT discovery."""
import hashlib
import hmac
import http.client
import json
import math
import os
import re
import signal
import ssl
import threading
from urllib.parse import urlsplit

METRICS = {
    "realtime_hash": ("Hashrate", "TH/s", None),
    "chip_temp_c": ("Hottest ASIC", "°C", "temperature"),
    "fan_status": ("Fan speed", "rpm", None),
    "power": ("Power", "W", "power"),
}

def read_miner(host, port, fingerprint):
    # The owner supplies the device certificate's SHA-256 fingerprint out of band.
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.check_hostname = False
    context.verify_mode = ssl.CERT_NONE
    conn = http.client.HTTPSConnection(host, port, timeout=5, context=context)
    try:
        conn.connect()
        cert = hashlib.sha256(conn.sock.getpeercert(True)).hexdigest()
        if not hmac.compare_digest(cert, fingerprint):
            raise ValueError("Device certificate mismatch")
        conn.request("GET", "/api/v1/dashboard", headers={"Cache-Control": "no-cache"})
        reply = conn.getresponse()
        if reply.status != 200:
            raise ValueError("Dashboard unavailable")
        snapshot = json.loads(reply.read(65536))
        if not isinstance(snapshot, dict) or not snapshot.get("hwtype") or not str(snapshot.get("elapsed", "")).isdigit():
            raise ValueError("Miner telemetry unavailable")
        values = {}
        for key in METRICS:
            try:
                value = float(snapshot[key])
                values[key] = value if math.isfinite(value) else None
            except (KeyError, TypeError, ValueError):
                values[key] = None
        return values, snapshot.get("version", ""), int(snapshot["elapsed"])
    finally:
        conn.close()

def discovery(node, version):
    topic = "nexusos/" + node
    device = {"identifiers": ["nexusos_" + node], "name": "NexusOS " + node,
              "manufacturer": "Canaan", "model": "Avalon Nano 3S"}
    if version:
        device["sw_version"] = version
    for key, (name, unit, device_class) in METRICS.items():
        entity = {"name": name, "unique_id": "nexusos_" + node + "_" + key, "device": device,
                  "state_topic": topic + "/state", "availability_topic": topic + "/availability",
                  "value_template": "{{ value_json." + key + " }}", "unit_of_measurement": unit,
                  "state_class": "measurement"}
        if device_class:
            entity["device_class"] = device_class
        yield f"homeassistant/sensor/nexusos_{node}/{key}/config", entity
    yield f"homeassistant/binary_sensor/nexusos_{node}/online/config", {
        "name": "Online", "unique_id": "nexusos_" + node + "_online", "device": device,
        "device_class": "connectivity", "state_topic": topic + "/availability",
        "payload_on": "online", "payload_off": "offline"}

def main():
    import time
    import paho.mqtt.client as mqtt

    miner = urlsplit(os.environ["MINER_URL"])
    if miner.scheme != "https" or not miner.hostname or miner.username or miner.password or miner.path not in ("", "/") or miner.query or miner.fragment:
        raise SystemExit("MINER_URL must be the HTTPS origin of your miner")
    pin = os.environ["MINER_CERT_SHA256"].replace(":", "").lower()
    node = os.environ["MINER_ID"]
    if not re.fullmatch(r"[0-9a-f]{64}", pin) or not re.fullmatch(r"[A-Za-z0-9_-]{1,48}", node):
        raise SystemExit("Check MINER_CERT_SHA256 and MINER_ID")
    topic = "nexusos/" + node
    stop, republish = threading.Event(), threading.Event()
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="nexusos_" + node)
    client.will_set(topic + "/availability", "offline", qos=1, retain=True)
    if user := os.getenv("MQTT_USERNAME"):
        client.username_pw_set(user, os.getenv("MQTT_PASSWORD"))
    tls = os.getenv("MQTT_TLS", "1")
    if tls not in ("0", "1"):
        raise SystemExit("MQTT_TLS must be 0 or 1")
    if tls == "1":
        client.tls_set(ca_certs=os.getenv("MQTT_CA_FILE"))

    def connected(c, userdata, flags, reason, properties):
        if not reason.is_failure:
            c.subscribe("homeassistant/status")
            republish.set()

    def message(c, userdata, msg):
        if msg.topic == "homeassistant/status" and msg.payload == b"online":
            republish.set()

    client.on_connect = connected
    client.on_message = message
    for sig in (signal.SIGTERM, signal.SIGINT):
        signal.signal(sig, lambda *_: stop.set())
    client.connect_async(os.environ["MQTT_HOST"], int(os.getenv("MQTT_PORT", "8883" if tls == "1" else "1883")), 30)
    client.loop_start()
    version = ""
    previous = None
    last_change = 0.0
    try:
        while not stop.is_set():
            if client.is_connected():
                online = False
                try:
                    values, current, elapsed = read_miner(miner.hostname, miner.port, pin)
                    now = time.monotonic()
                    if elapsed != previous:
                        last_change, previous = now, elapsed
                    online = now - last_change < 30
                    if version != current:
                        version = current
                        republish.set()
                except (ValueError, OSError, http.client.HTTPException):
                    pass
                if republish.is_set():
                    republish.clear()
                    for dest, config in discovery(node, version):
                        client.publish(dest, json.dumps(config), qos=1, retain=True)
                if online:
                    client.publish(topic + "/state", json.dumps(values, allow_nan=False), qos=1, retain=True)
                client.publish(topic + "/availability", "online" if online else "offline", qos=1, retain=True)
            stop.wait(10)
    finally:
        if client.is_connected():
            info = client.publish(topic + "/availability", "offline", qos=1, retain=True)
            info.wait_for_publish(timeout=2)
            if info.is_published():
                client.disconnect()
            # A lost connection before acknowledgement leaves the broker's offline will armed.
        client.loop_stop()

if __name__ == "__main__":
    main()
