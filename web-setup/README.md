# Set up your Pocket Pet

**Unofficial experiment for Amplifier Unified.** Pocket Pet is independently maintained. Amplifier Unified does not provide official support for this device.

[**Phone setup**](https://colombod.github.io/amplifier-unified-pocket-pet/) · [**USB settings**](https://colombod.github.io/amplifier-unified-pocket-pet/#usb)

The pet and gateway must share a LAN. A phone hotspot while travelling cannot reach the gateway at home.

Use a Waveshare ESP32-S3-Touch-AMOLED-1.8 **V2**, a USB data cable, and desktop Chrome or Edge. The public web app configures an installed pet. For a board running its factory demo, use the [first-install guide](../docs/team-prototype.md#first-install-on-a-new-board).

| Installed firmware | Where to start |
| --- | --- |
| 0.3.21 Amplifier | Use **Phone setup**. This version predates USB settings. |
| 0.3.22 setup preview or the pinned 0.3.23 wake preview | Choose **USB settings**. Enter the Wi-Fi network name manually on firmware that lacks scanning. |
| 0.3.24 setup preview | Choose **USB settings** or scan the QR code on the pet. |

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

Run `npm ci`, then `npm run build` to reproduce the public setup site. Run `npm test -- --settings-only` to check phone instructions, USB settings with simulated devices, and the contents of the published site.
