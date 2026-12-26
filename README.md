# Task 04: Complete IoT system (room monitor)

```mermaid
flowchart LR
  S[DHT22 sensor] --> E[ESP32]
  E -- WiFi + MQTT --> B[HiveMQ public broker]
  B -- WebSocket --> D[Web dashboard]
```

## How to run
1. Create an ESP32 project on https://wokwi.com and add `sketch.ino`, `diagram.json` and `libraries.txt`.
2. Start it. In the serial monitor enter the WiFi name (`Wokwi-GUEST`), an empty password, and a unique topic.
3. Open `index.html` in a browser, enter the same topic and press Connect.
4. Slide the switch to go offline, wait a minute, slide it back. The stored readings arrive together.

## Power
- The ESP32 deep sleeps for 20 s between readings.
- The WiFi radio is on only while sending, and connecting gives up after 10 s.
- Power use was not measured (simulation only).

## Reliability
- Up to 50 unsent readings are kept in RTC memory, which survives deep sleep. The oldest is dropped when full.
- A reading is removed only after `publish()` succeeds.

## Secrets
WiFi details and the topic are typed once over serial and stored in the ESP32's flash (NVS). They are not in the source code or the repo. NVS is not encrypted by default. Restarting the Wokwi simulation may ask for them again.

## Limitations
- The public broker has no login or encryption from the device, so anyone who knows the topic can read or send data.
- QoS 0: a message can be lost if the link drops while sending.
- The dashboard shows only what arrives while it is open.
