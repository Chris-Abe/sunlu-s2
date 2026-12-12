# Firmware assets

Verify every download against `SHA256SUMS` before flashing.

- `esp32-s3-controller-factory.bin`: merged bootloader, partition table,
  boot-app selector, and controller application for a blank matching S3.
- `esp32-s3-controller.bin`: controller application image for OTA workflows.
- `sn8f5703a-executor.bin`: recommended SN8 image for the S3 architecture.
- `sn8f5703a-safe.bin`: heater-disabled SN8 validation image.
- `sn8flash-esp32-s3-adapter-factory.bin`: merged image for a blank matching
  ESP32-S3 SN8Flash adapter board.
- `sn8flash-esp32-s3-adapter.bin`: adapter application image.

Flash an ESP32 factory image at offset zero:

```sh
python3 -m esptool --chip esp32s3 --port SERIAL_PORT \
  write_flash 0x0 FACTORY_IMAGE.bin
```

Flash SN8 images only with `sn8flash`, normal 24 V appliance power removed,
and only the main bank selected. Follow [../INSTALL.md](../INSTALL.md).

Run `python3 release-assets/verify.py` from the repository root to verify the
checked package. The tag workflow runs the build and test suite before opening
a GitHub release draft for review.

Tag builds package both ESP32 applications directly from the tested checkout.
The draft uses the workflow artifact and its matching checksums. Build paths
and timestamps can change hashes between local and CI builds. Verify downloads
with the checksum file from the same release. To refresh the local package,
build both ESP32 projects from a clean checkout without private headers, then
run `python3 release-assets/package.py v1.2.0` from the repository root.
