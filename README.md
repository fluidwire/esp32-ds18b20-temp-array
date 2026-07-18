# esp32-ds18b20-temp-array — read multiple DS18B20 probes and publish each by address

Sample sketch for an [ESP32 dev board](https://fluidwire.com/) that discovers every **DS18B20** temperature probe on a single OneWire bus and publishes each reading to MQTT, keyed by the probe's factory-unique 64-bit address.

Pattern shown: enumerate many 1-Wire sensors on one GPIO and report each independently — the standard approach for fridge, aquarium, cold-chain, and server-rack monitoring where several probes share one data line.

## What you need

- 1x ESP32 dev board
- 1 or more DS18B20 probes (bare or waterproof)
- 1x 4.7kΩ resistor (single bus pull-up)
- MQTT broker
- WiFi network

## Wiring (all probes share one bus)

| DS18B20 pin | ESP32 pin |
|-------------|-----------|
| VDD (red)   | 3V3       |
| GND (black) | GND       |
| DATA (yellow) | GPIO4   |

Add one **4.7kΩ resistor between DATA and 3V3** for the whole bus (not one per probe). All probes connect to the same three wires in parallel — the unique ROM address is how the sketch tells them apart.

## Required libraries

Install via Library Manager:

- **OneWire** by Paul Stoffregen
- **DallasTemperature** by Miles Burton
- **PubSubClient** by Nick O'Leary

## Setup

1. Copy `config.h.example` → `config.h`. Fill in WiFi + MQTT.
2. Wire the probes onto GPIO4 with the shared pull-up.
3. Flash. Serial Monitor at **115200 baud**.

## Expected serial output

```
[ds18b20] probes found: 2
  probe 0 -> 28ff641e0417035c
  probe 1 -> 28aa112233445566
[wifi] connecting to my-ssid
....
[wifi] IP: 192.168.1.42
[mqtt] connecting... ok
[mqtt] fluidwire/demo/ds18b20/28ff641e0417035c -> 24.50
[mqtt] fluidwire/demo/ds18b20/28aa112233445566 -> 4.06
```

Each probe publishes to `fluidwire/demo/ds18b20/<address>` (retained), and the live probe count to `fluidwire/demo/ds18b20/count`.

## Troubleshooting

- **probes found: 0** — check the pull-up resistor (4.7kΩ between DATA and 3V3) and that VDD is on 3V3, not 5V. A missing pull-up is the number-one cause.
- **Reading of -127.00** — that's `DEVICE_DISCONNECTED_C`; the probe answered enumeration but the read failed. Usually a loose DATA wire or an underpowered long cable run. The sketch skips these rather than publishing garbage.
- **85.00 on first read** — the DS18B20 power-on default. It clears once a real conversion completes; the broadcast `requestTemperatures()` handles this.
- **Only some probes appear** — long parasitic runs or too many probes on a weak pull-up. Use normal (VDD) power as wired here, and shorten the bus.

## Security note

This example connects to an open test broker over plain TCP (port 1883) for simplicity. For anything beyond a bench demo, use an authenticated broker over TLS (port 8883) with `WiFiClientSecure` — see the `esp32-mqtt-tls-secure` example. Never hard-code production credentials; keep them in `config.h`, which is git-ignored.

## License

MIT — see [LICENSE](LICENSE).

## Got stuck?

Drop by [fluidwire.com](https://fluidwire.com/) — happy to help.
