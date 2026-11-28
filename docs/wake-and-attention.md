# Wake phrase and silent gateway messages

The 0.3.23-wake-preview source targets the provisioned Waveshare AMOLED 1.8 V2 and the LAN gateway in this checkout.

## On the pet

1. Open **Settings → Wake phrase → Teach a phrase**. Say the same short phrase three times, pausing between repetitions and following the screen. Choose roughly a half-second to two seconds of distinctive speech. Retraining disables wake and replaces the saved template only when all three samples agree and storage succeeds.
2. Choose **Enable saved phrase** and return to the home screen. A configured, connected host bridge is required. The running sampler shows **Wake armed**. The ES8311 captures locally with the DAC and external amplifier disabled. The pet stores three spectral templates in NVS. It releases the codec before starting the ordinary voice session. Idle samples stay on the device.
3. Talk normally. Silence during the human turn ends media after 90 seconds. When wake is enabled and this gateway has confirmed inbox support, 90 consecutive seconds waiting for work can also close media. The accepted command continues on Unified. A legacy gateway retains its existing open-call waiting behavior. The existing absolute call cap still applies.
4. Explicitly tapping mute during a call also disables the wake phrase. Enable the saved phrase again to resume hands-free use. A taught phrase can be enabled or disabled on the private phone setup page and through compatible USB settings. Teaching requires the on-device screen.

The detector compares the shape and timing of the speaker's phrase. It operates on 20 ms frames and supports one taught phrase at a time. Home-screen recognition pauses during setup, calibration, power prompts and other audio use. False wakes and missed phrases depend on the speaker, room, placement and gain. The manual voice button remains available.

## Receiving a message

The pet polls the configured private LAN gateway over authenticated HTTPS while voice is closed. It normally checks every 20 seconds and backs off to 60 seconds after a failure. A **Gateway message** button opens the text on the pet. **Back** keeps it pending. **Mark as read** dismisses the displayed revision. Neither action starts the mic, speaks a reply, sends a command nor grants an approval. The user can wake the pet or tap the normal voice button to continue in the bound chat.

For a late reply, the gateway must match the persisted command ID and transcript digest against the bound native conversation and verify the completed generation. It can do this while the voice bridge is stopped. It uses a separate read-only observation for slow Unified reads and rechecks the binding before delivery. A reply already claimed for voice playback is excluded from this inbox, including when playback was interrupted.

A trusted gateway-side producer can publish a new question with the following command from the gateway's installed Python environment. Use the state root and exact binding/session IDs of the intended pet. The original project supports one bound chat. The question text is read from standard input.

```sh
python -m pet_bridge.attention --state-root "$POCKET_GATEWAY_STATE_ROOT" \
  --binding-id "$POCKET_BINDING_ID" --session-id "$POCKET_GATEWAY_SESSION_ID" \
  --question-id release-target --revision 1 <<< 'Which release branch should I use?'
```

Repeating the same ID and revision is idempotent. A larger revision supersedes it and an old acknowledgement cannot dismiss the replacement. The private host SQLite inbox holds up to 256 items, expires items after seven days and removes message text on dismissal. Native approval prompts need their own supported Unified integration. This producer issues ordinary gateway questions.

## Verification before installation

- Build the normal target using the pinned offline ESP-IDF 5.5.4 environment. Run the maintained native suite, including `tests/run_attention.sh`, and `apps/unified-pet/tests/proofs/check.sh` with Lean 4.19.
- Run `python -m unittest tests.test_silent_attention` from `bridge` in its test environment for the real gateway handler, journal, binding and simulated delayed Unified response. Run the full gateway suite for compatibility.
- On macOS, create a temporary fixture directory and pass it to `apps/unified-pet/tests/test_wake_speech.py` and `apps/unified-pet/tests/test_wake_worker.py`. The first uses the offline Samantha voice and FFmpeg. The second runs the production wake worker and DSP with a simulated codec, NVS and task scheduler.
- Physical acceptance requires the matched board and gateway, a fresh private backup, the user's own voice, silence through the cutoff and a displayed late reply or new question with the mic closed. Host tests cannot establish those measurements.

### Pre-flash results for 0.3.23-wake-preview

The V2 app image is 7,540,944 bytes, SHA-256 `e8aacfd4dabdbbcc4f78f95a3593cca1207e76f829d0f8133028eea534e01168`. The copy packaged for the browser has the same digest.

- Offline speech tests recognized both taught phrases on all six held-out clean, quieter and noise-mixed inputs. They recorded zero detections on 13 negative inputs with one synthesized speaker. The production wake worker passed enrollment, cancellation, preference-write failure and single-trigger codec handoff with simulated hardware.
- The gateway integration test accepted one command, ended media after a simulated 90-second wait and fetched the exact reply 120 seconds later. Reading the message issued zero new commands or voice sessions. An older question receipt left the updated question pending. All 1,608 gateway tests passed.
- The app, historical root and shared native suites passed. The audio backpressure harness initially missed its backlog target on host timers. It now holds the simulated transport until both the original delay and the intended backlog have occurred. The queue bounds, byte accounting and production voice path retain their original checks.
- Lean checked the wake policy. CBMC passed 380 checks across the policy harness. Setup-page and browser tests passed with simulated USB flash and settings.

Physical enrollment, false wakes in the owner's room, battery draw and delivery through the installed gateway still require the V2 hardware and matching gateway deployment.
