# Device connectivity decision

The Waveshare ESP32-S3 Touch AMOLED 1.8 V2 prototype supports LAN use only. Connect the pet and its Amplifier gateway to the same local network. Away-from-home functionality is unavailable.

On 29 November 2026, a V2 board running firmware from `98ad816` joined a cellular hotspot using a saved profile and acquired an IP address with wake listening disabled. During the native gateway probe, available internal RAM peaked at 188,983 bytes in the two-second sampling window. The 204,800-byte minimum stopped the probe before Tailscale joined. The board stayed on Wi-Fi and the probe cleaned up without a restart. The Lean estimate for moving display scratch to PSRAM was conditional on how much internal RAM remained free. Use a measurement from the running application to decide whether it can start the tunnel.
