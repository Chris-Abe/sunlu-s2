# Security policy

Report vulnerabilities privately to the repository owner through GitHub's
private vulnerability-reporting feature when enabled. Do not publish working
exploits for heater control, OTA authentication, or local-network command paths
before a fix is available.

Use only on a trusted local network. HTTP reads, metrics and Stop are
available without credentials. Other HTTP commands require the optional
X-Dryer-Key header when a command key was provisioned. Existing installations
remain open until configured. The SSE token is available in the local
configuration response. ArduinoOTA requires its own password.

HTTP and MQTT are unencrypted. Anyone able to observe traffic may see the
command key. Use a unique key, protect the setup network during provisioning,
restrict broker access separately and never expose the dryer to the Internet.

For a suspected safety defect, disconnect normal appliance power and include
the board revision, firmware hashes, operating state, temperature history, and
redacted black-box export in the report.
