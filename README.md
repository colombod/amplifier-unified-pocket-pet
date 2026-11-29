# Pocket Pet for Amplifier Unified

**Unofficial experiment for Amplifier Unified.** Pocket Pet is independently maintained. Amplifier Unified does not provide official support for this device.

**A pocket-sized voice companion for the work you already do in Amplifier Unified.** Tap the mic, ask your Unified chat a question, and hear the answer from the pet without opening your laptop.

<img src="assets/amplifier-assistant-preview.png" width="192" height="208" alt="Amplifier Assistant, the blue hovering mascot, from an exported RGB565 frame" />

[**Open Pocket Pet setup**](https://colombod.github.io/amplifier-unified-pocket-pet/) · [**Install preview 0.3.24**](https://colombod.github.io/amplifier-unified-pocket-pet/#firmware) · [GitHub release](https://github.com/colombod/amplifier-unified-pocket-pet/releases/tag/v0.3.24-setup-preview)

## Try it on your pet

| What you want to do | Where to start |
| --- | --- |
| Update a configured Waveshare AMOLED 1.8 V2 | Open **Firmware** in desktop Chrome or Edge. Identify your pet, save its full backup, then choose **Flash firmware**. [Installer](https://colombod.github.io/amplifier-unified-pocket-pet/#firmware) |
| Change Wi-Fi, a gateway token or wake settings from a laptop | Open **Settings → Phone setup** on the pet, then **Find a pet** in the web app. [USB settings](https://colombod.github.io/amplifier-unified-pocket-pet/#usb) |
| Configure from a phone | Scan the Wi-Fi QR code on the pet, join its setup network and open **192.168.4.1**. [Phone instructions](https://colombod.github.io/amplifier-unified-pocket-pet/) |
| Set up a factory board or a new gateway | Follow the [first-install and gateway guide](docs/team-prototype.md#start-here). |

The browser updater accepts recognized 0.3.21, 0.3.22 and 0.3.23 images on a provisioned V2. The live Pages installer was verified in desktop Edge on a physical V2 pet upgrading from 0.3.21 to 0.3.24, including a full 16 MiB backup, application readback, touchscreen navigation, Wi-Fi reconnection and saved settings. [Step-by-step guide](web-setup/README.md)

### Switch between home Wi-Fi and a hotspot

In the development firmware, open **Settings → Saved Wi-Fi** and tap the network name. If the phone setup QR code is already on screen, tap **Back / Done** to reach the gear. The released 0.3.24 firmware has the single-network setup.

To add your hotspot the first time, enable it on the phone and use **USB settings** in Edge on your laptop to enter its network name and password. The phone can keep providing the hotspot throughout setup. Once the pet connects, both the hotspot and the old home network appear in **Saved Wi-Fi**. The pet remembers up to four networks. Adding a fifth replaces the least recently used one.

Phone and USB setup also show **Saved Wi-Fi**. Choose an entry to reconnect or remove it from the list. The first entry is the boot preference. Removing the current network keeps the radio connected until the link drops.

The connection line shows which network the radio joined. A successful selection also chooses the network for the next boot. If the selected network is unavailable, the previous preference remains available for reconnection.

## How it works

1. **The pet** is a Waveshare ESP32-S3 board with a touchscreen, microphone, and speaker. Tap the mic to start a call over Wi-Fi.
2. **The Pocket gateway** runs on your Linux host. It uses OpenAI GPT-Live for voice and a paired companion credential to send requests to the Unified chat you selected during setup.
3. **Your existing Unified chat** does the work. The pet shows **Accepted** when Unified accepts a request, then speaks the reply when it comes back. Pocket is a companion, not a separate assistant or a replacement for Unified.

The LAN preview is usable with **one selected chat and one request at a time**. Wait for the spoken answer before asking another question. Follow-ups are not queued; during a slow request the pet may speak once while sending and once while waiting for the reply. **Mic Off** ends the audio, not work Unified already accepted. There is no background playback, remote mic reopening, off-home device access, or on-device workspace switching in this release.

## Hands-free voice

Teach the pet a phrase three times in **Settings → Wake phrase**. With the matching gateway, the pet can show late replies and new questions after network audio closes. [Wake phrase and silent gateway messages](docs/wake-and-attention.md)

## Install, deploy, and configure

**You’ll need:** a **Waveshare ESP32-S3-Touch-AMOLED-1.8 V2** (not the LCD-1.83 or earlier AMOLED version), a USB-C data cable, a phone, and a 2.4 GHz LAN. The gateway needs a Linux host with stock Amplifier Unified, a TLS certificate the pet trusts, and your own OpenAI API key with `gpt-live-1` access. The live voice path was verified with stock Unified `0.119.1`; run the guide’s compatibility check before pairing a different release.

| Step | What to do |
| --- | --- |
| **1. Get the release** | Use the [0.3.24 preview](https://github.com/colombod/amplifier-unified-pocket-pet/releases/tag/v0.3.24-setup-preview) for the matching gateway source and browser installer. |
| **2. Deploy the gateway** | [Set up the Linux service](bridge/deploy/README.md), [pair it with stock Unified](docs/team-prototype.md#2-prepare-unified-and-the-gateway), and select a chat. Verify the [TLS LAN listener](bridge/deploy/README.md#check-the-current-start) before making a paid call. |
| **3. Install the firmware** | Use the [browser installer](https://colombod.github.io/amplifier-unified-pocket-pet/#firmware) on a recognized, configured pet. For a factory board use the [first-install instructions](docs/team-prototype.md#first-install-on-a-new-board). |
| **4. Configure the pet** | Open **Settings → Phone setup** and use the QR code or the [USB settings page](https://colombod.github.io/amplifier-unified-pocket-pet/#usb). The [firmware manual](docs/firmware-manual.md) explains the gateway fields. |
| **5. Hear a reply** | Tap the mic, wait for **Listening**, and ask: **“Ask Unified what this chat is called.”** Wait for **Accepted** and the spoken answer, then check that the request landed once in the selected chat. See the [first-call checklist](docs/team-prototype.md#first-spoken-check) if it doesn’t. |

**Privacy and cost:** During a call, OpenAI processes microphone audio and the reply text used for speech. Voice and Unified model usage can incur charges. Check the actual chat for consequential details: spoken output is not guaranteed to be verbatim.

Real spoken replies have been verified on the maintainer’s provisioned board. A separate fresh-board and fresh-host install has not yet been verified end to end. See the [delivery brief](PROJECT-BRIEF.md#delivery-sequence) for evidence and the [issue tracker](https://github.com/colombod/amplifier-unified-pocket-pet/issues) for future work.

## Understand or extend Pocket Pet

| Guide | Start here for |
| --- | --- |
| [Vision](docs/VISION.md) | The experience Pocket Pet is meant to deliver beyond the LAN preview |
| [Architecture](docs/ARCHITECTURE.md) | The device, gateway, and Unified boundaries; hardware and build references; where to change and test each part |
| [Delivery contract](docs/CONTRACT.md) | Product promises, their limits, and how to verify them |
| [Firmware user manual](docs/firmware-manual.md) | The pet's controls, phone setup screens, gateway values and tokens, and troubleshooting |
| [Setup and build guide](docs/team-prototype.md#start-here) | Exact board, firmware build, first install, preserving settings, and offline checks |
| [Custom artwork and name](docs/team-prototype.md#custom-artwork-and-name-source-builds) | Atlas format and source edits before making your own build |
| [Gateway deployment](bridge/deploy/README.md) | Running the Linux service and checking the TLS listener |

## License

The original Pocket project code and documentation, the supplied Amplifier
Assistant mascot artwork, and the previews and firmware graphics derived from
that artwork are covered by the [MIT License](LICENSE). The
[mascot provenance record](assets/source/amplifier-assistant.provenance.json)
identifies the exact upstream artwork. Third-party components, fonts and data
keep their own licenses and notices; the project license does not replace them.
