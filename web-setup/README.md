# Set up your Pocket Pet · LAN preview 0.3.25

**Unofficial experiment for Amplifier Unified.** Pocket Pet is independently maintained. Amplifier Unified does not provide official support for this device.

[**Firmware status**](https://colombod.github.io/amplifier-unified-pocket-pet/#firmware) · [**Configure over USB**](https://colombod.github.io/amplifier-unified-pocket-pet/#usb) · [**Release files**](https://github.com/colombod/amplifier-unified-pocket-pet/releases)

The pet and gateway must share a LAN. A phone hotspot while travelling cannot reach the gateway at home.

Use a Waveshare ESP32-S3-Touch-AMOLED-1.8 **V2**, a USB data cable, and desktop Chrome or Edge. The public web app configures an installed pet. For a board running its factory demo, use the [first-install guide](../docs/team-prototype.md#first-install-on-a-new-board).

| Installed firmware | Where to start |
| --- | --- |
| 0.3.21 Amplifier | Use **Phone setup**. This version predates USB settings. |
| 0.3.22 setup preview or the pinned 0.3.23 wake preview | Choose **USB settings**. Enter the Wi-Fi network name manually on firmware that lacks scanning. |
| 0.3.24 setup preview or 0.3.25 LAN preview | Choose **USB settings** or scan the QR code on the pet. |

**Public availability.** GitHub Pages serves phone instructions and USB settings. The 0.3.25 firmware is held for a backed-up test on a physical V2.

## Test the installer on a configured pet

1. **Identify the board.** Finish any voice session, close other serial tools, and open the installer. Confirm the V2 model and choose **Connect for update**. This restarts the selected pet. For older firmware, follow the unplug/reconnect prompts, leaving other boards connected.
2. **Save the backup.** Choose **Save full backup** and create a new private file. Keep the cable connected while the browser reads all 16 MiB, checks each 64 KiB against the chip, then reopens the saved file and checks its SHA-256. The backup includes credentials.
3. **Install.** Once the installer confirms the backup and shows the installed version, choose **Flash firmware**. It writes the application, reads it back and checks the flash outside the update area.
4. **Check the restart.** Wait for the verified restart message. On the pet, open **Settings → Phone setup** and check for **0.3.25-lan-preview**. Keep the backup.

![Browser installer showing the V2 board selection and separate backup and flash actions](installer-preview.png)

## Physical verification

On 29 November 2026 the live Pages installer upgraded a configured V2 pet from 0.3.21 to 0.3.24 in Microsoft Edge on macOS. Edge read all 16,777,216 bytes and verified the saved backup before flashing. The installed application matched the published SHA-256, and the surrounding flash matched the backup before restart. After boot, all 15 saved pet settings matched, Wi-Fi reconnected, and the owner confirmed that the Settings gear and Back button both responded to touch.

## Change settings

| From your phone | From your computer |
| --- | --- |
| Open **Settings → Phone setup** on the pet. Scan the Wi-Fi QR code, stay on that network, and open **192.168.4.1**. | Open **Settings → Phone setup** on the pet. In the web app choose **USB settings → Find a pet**. Match the displayed setup network name, then enter the password from that pet’s screen and choose **Use this pet**. |

Choose a nearby 2.4 GHz network or enter its name. On 0.3.24 a blank Wi-Fi password keeps the saved password for that same network. Wait for the pet to confirm it connected and saved. Configure the LAN gateway address and pet token here. Leave a saved token blank to keep it. The Waveshare ESP32-S3 Touch AMOLED 1.8 V2 prototype supports LAN use only. Connect the pet and its Amplifier gateway to the same local network. Away-from-home functionality is unavailable. [Gateway setup and chat selection](../docs/team-prototype.md#2-prepare-unified-and-the-gateway)

For hands-free voice, teach your phrase on the pet and enable it after enrollment. Late replies and new questions use the gateway from this release. [Wake phrase instructions](../docs/wake-and-attention.md)

## If a step stops

If the USB backup stops, flashing stays disabled. The installer attempts a normal restart and waits for the original application to report its screen ready. If the screen stays blank, unplug and reconnect the pet. A zero-byte file from an interrupted read is empty. Keep your last verified backup.

| What you see | What to do |
| --- | --- |
| No port or several similar ports | Use a data cable and **Choose a USB port**. Follow the cable check for older builds. Leave the other devices connected. |
| The installer refuses the board, partition layout or installed image | Check the V2 model and original firmware. Keep the current installation intact. |
| A settings save loses its acknowledgement | Reconnect and refresh status before deciding whether to repeat the save. |
| Flash verification fails or power is interrupted during a write | Keep the backup. If still powered, leave the pet powered and stop the update. Record the installer message and review the [recovery guidance](../docs/team-prototype.md#update-a-pet-thats-already-set-up) before rebooting or writing again. |

## Build and verify

Run `npm ci` here. Use `npm run build -- --settings-only` to reproduce the public Pages site without distributing firmware. Run `npm run build -- /path/to/preview/unified_pet.bin` using the exact image identified in `firmware.json`. Independently rebuilt firmware can have a different digest because ESP-IDF embeds build metadata. Check the application first and update the pin intentionally when preparing a new preview.

For `npm test`, set `PET_PRIOR_APP` to the public 0.3.21 release's unified_pet.bin and `PET_PARTITION_TABLE` to the supported build's partition-table.bin. Set `CHROME_PATH` when Chrome is outside the default macOS location. The tests use fake Web Serial and synthetic flash populated with public firmware bytes. They do not request a real port. The production firmware admission test is included in the app native suite. Run `npm test -- --settings-only` against the public build to exercise pairing and settings and verify that it contains no firmware image or flash controls.

The 0.3.25 LAN candidate recognizes the pinned 0.3.21 through 0.3.24 images. The deployed site and release archive have their own version pins. See [wake and attention](../docs/wake-and-attention.md) for the paired gateway requirement, configuration and outstanding physical checks.
