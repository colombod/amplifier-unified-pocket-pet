# Browser setup preview

Phone setup starts at **Settings → Phone setup** on the pet. Scan its Wi-Fi QR code and open **192.168.4.1** on the joined phone. On a computer, use **USB settings → Find a pet**. The browser reads the public board/version and setup-network name from compatible pets previously authorized in this browser. Use **Choose a USB port** to grant access to a new pet. Match the name on its screen, then enter its displayed setup password. Older builds use the unplug/reconnect cable check, which rejects unrelated port changes.

The phone and USB pages use the same gateway, Unified peer, Tailscale key and wake controls. Version 0.3.24 adds USB network scanning and reuses a saved Wi-Fi password only for the same SSID. Existing OpenAI keys, pet gateway tokens and Tailscale keys can be kept by leaving those inputs blank. Saving peer or gateway settings leaves the gateway's bound Unified chat in place. The gateway operator performs native Unified pairing and project/chat binding on the host.

The USB page reports Wi-Fi settings saved after a later device status confirms connection to the selected SSID and a newer save generation. A disconnected save can have an unknown outcome. Reconnect and check status before repeating it.

The Firmware tab resets the selected port into the Espressif loader. It requires a matching 16 MB ESP32-S3, recognized application digest, matching partition table and compatible chip revision. Store the full backup in a new private local file. The site verifies the saved file, asks for a separate Flash action, checks the entire flash again and writes only the candidate app at 0x10000. It verifies the new image and the untouched regions before restarting. Keep a failed update connected or disconnect without rebooting. The [project updater](../apps/unified-pet/scripts/update_app.py) describes the supported layout. The backup contains credentials and belongs outside Git.

## Build and verify

Run `npm ci` here. Run `npm run build -- /path/to/preview/unified_pet.bin` using the exact image identified in `firmware.json`. The reviewed preview binary is also included in the published setup archive. Independently rebuilt firmware can have a different digest because ESP-IDF embeds build metadata. Check the application first and update the pin intentionally when preparing a new preview.

For `npm test`, set `PET_PRIOR_APP` to the public 0.3.21 release's unified_pet.bin and `PET_PARTITION_TABLE` to the supported build's partition-table.bin. Set `CHROME_PATH` when Chrome is outside the default macOS location. The tests use fake Web Serial and synthetic flash populated with public firmware bytes. They do not request a real port. The production firmware admission test is included in the app native suite. The Pages workflow deploys the digest-pinned, self-contained release archive when the pages/setup-preview branch advances.

The 0.3.24 candidate recognizes the pinned 0.3.21 release, 0.3.22 setup preview and 0.3.23 wake preview. The deployed site and release archive have their own version pins. See [wake and attention](../docs/wake-and-attention.md) for the paired gateway requirement, configuration and outstanding physical checks.
