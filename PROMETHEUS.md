# SUNLU S2 Prometheus and Grafana

These endpoints are live on the installed, OTA-valid
`2026.09.06-streaming-sse-v3` firmware.

The ESP32-S3 firmware exposes Prometheus text format at:

```text
http://DRYER_IP/metrics
```

The endpoint is read-only and follows the controller's existing trusted-LAN
access model. A 10-second scrape interval is sufficient for thermal telemetry
and avoids unnecessary requests to the appliance:

```yaml
scrape_configs:
  - job_name: sunlu_s2
    scrape_interval: 10s
    scrape_timeout: 3s
    static_configs:
      - targets: [DRYER_IP:80]
```

Import `grafana.json` in Grafana and select the Prometheus datasource when
prompted. The dashboard covers temperature, humidity, commanded and executed
outputs, SPI/control timing, network health, memory, safety state, and
black-box event counters.

The persistent diagnostic ring is available as JSON at:

```text
http://DRYER_IP/api/black-box
```

It retains the newest 16 anomaly records in LittleFS. Each record includes the
event snapshot plus four 10-second pre-event context snapshots. Events include
ESP boot, Wi-Fi and SN8 link transitions, SN8 restarts, control gaps, SPI and
SN8 protocol errors, SSE stalls, safety warnings, and persistent mismatches
between commanded and executed heater/fan/LED outputs. NVS writes are queued
to the network task and never performed by the 50 Hz control task.
