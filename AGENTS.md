# ESP32 pet project

## Current delivery direction

Ship a portable voice interface to **all authorized Amplifier Unified work**, on the same LAN as the gateway: existing conversations/workspaces, status and attention, answering waiting questions, and starting new work/workspaces. The selected-session round trip is one working increment, not a permanent binding or the whole product.

Use `docs/VISION.md` for direction, `docs/ARCHITECTURE.md` for the design and extension points, `docs/CONTRACT.md` for promises, and `PROJECT-BRIEF.md` for sequencing and evidence. Apply Microsoft Amplifier Converge through these concise documents, not new enforcement machinery. Reuse existing device and Unified capabilities; do not replace the project with a new chatbot, manager runtime or orchestration framework. Each increment must produce a usable integrated outcome. An architectural change needs an evidenced obstacle to that outcome, not a preference for a new design.

Keep the normal pet UI free of diagnostic/test controls and extra Stop buttons. One clear voice control, honest state, context choice and useful Settings are sufficient. Cosmetic cleanup must not silently bypass explicit send/approval semantics. Source changes, builds, installation and physical acceptance are distinct; never claim the device changed before installation. Own ordinary repairs/checks and reuse valid evidence instead of returning the user to repeated component tests. Preserve actual Stop, paid/device limits, credentials, backups and uncertain outcomes.

This standalone project is authorized by the user. The prior mobile-capture experiment restrictions do not apply here. Work only in this project and its Docker resources; preserve unrelated projects and services.

Use Docker for ESP-IDF, compiler, CMake, Ninja and component dependencies. Keep the Mac free of a global ESP-IDF installation. A project-local Python environment for esptool/serial is allowed when needed. Do not read unrelated credentials or put secrets in source, logs, images, URLs or chats.

Corrected hardware identity (from original factory app strings and CO5300 driver): Waveshare ESP32-S3-Touch-AMOLED-1.8 V2, 368x448 AMOLED, 16 MB flash, 8 MB octal PSRAM, ES8311 microphone/speaker. The initial user-provided LCD-1.83 documentation was for a different board; do not reuse that pinout or ST7789 driver. Use waveshare/esp32_s3_touch_amoled_1_8 BSP 2.0.3 for the CO5300/CST820 revision. Start hardware work from the official Waveshare BSP/examples; verify pins and codec setup rather than borrowing another board's definitions.

The initial standalone bring-up delivered the pet, phone-friendly provisioning and GPT-Live experiments; it is not the current product destination. Reuse that work. Use current official OpenAI documentation: GPT-Live is not the same wire protocol as legacy Realtime. The user explicitly requested GPT-Live. Do not silently substitute a model.

The current artwork is the owner-supplied Amplifier mascot, displayed as **Amplifier Assistant**. Its pinned source and project-specific provenance are in `assets/source/amplifier-assistant.webp` and the adjacent provenance JSON. Export its v2 cells deterministically; preserve the animation cadence and do not import account metadata or change any upstream pet selection. Historical artwork and physical evidence are not qualification of a new build. Keep the UI simple and readable on the physical display. Never start the microphone/API session before the user's action. Clearly show connecting, listening, speaking, disconnected and error states.

The upstream product goal is a portable voice manager across Amplifier Unified workspaces: new work, existing sessions and attention questions. Read docs/intent.md and docs/VISION.md. The older Raspberry Pi/OpenClaw proposal is historical, not the selected Unified integration. Keep the voice/backend seam replaceable; do not build Slack, Vercel, cloud queues or distributed orchestration now. See PROJECT-BRIEF.md.

Validate builds and hardware separately. Building is not proof that display, touch, microphone, speaker or live API access works. Back up existing board flash before replacing firmware; do not flash merely to test environment setup. Ask for deployment approval only after a concrete build and recovery plan exist.

## Project skills

Procedures for this project live in `.amplifier/skills/` and ship with the repository. Load the one that matches before working that way; register the folder first if your session does not list them (`load_skill(source="<this checkout>/.amplifier/skills")`).

| Skill | Use it when |
| --- | --- |
| `pet-voice-triage` | a spoken call failed or sounded wrong: find the cause from recorded counters before changing code |
| `pet-device-bench` | a firmware question needs a measurement on the physical pet, from USB, with nobody pressing the mic |
| `pet-unified-compat` | Unified was updated, another Unified release is targeted, or the gateway is refused |

Keep them true: when a procedure or a measured fact changes, change the skill in the same commit.

## Tracking and upstream boundaries

Use Beads (`bd`) for durable tracking in repositories that include it. Read `.agents/skills/beads/SKILL.md` or `~/.agents/skills/beads/SKILL.md`, then run `bd prime` when context is missing. Use `bd ready`, `bd show`, `bd update --claim` and `bd close` for issue operations. Use `bd remember` for persistent memory; do not create Markdown TODO queues or ad hoc memory files. No active Beads database was present at this firmware handoff. Preserve existing GitHub spike references as historical evidence; do not close them because an isolated device test passes.

Preserve original quotations and evidence in docs/intent.md. Current direction is in docs/VISION.md; the delivery contract distinguishes explicit requirements from proposed checks. Pocket develops, tests and ships against supported Amplifier Unified releases with their shipped runtime. Do not modify Unified, replace its dependencies, or open patches for it. Report feature gaps or bugs through Unified feedback with user impact, versioned findings and suggested behavior. Use supported interfaces only: do not invent endpoints from action names, forge human provenance, bypass ownership, silently take over sessions, or replay uncertain commands. No server changes or Tailscale enrollment are implied by device work. The isolated Responses voice test is historical and has no Unified access.

Keep flash backups, credentials, enrollment keys, raw serial logs, raw audio and build outputs out of Git. Inspect staged content before every push. Record exact versions, failures and validation limits in sanitized evidence. Historical Linux toolkit work in docs/development-toolkit.md remains a separate record; this Mac uses Docker instead.

## Supported firmware and shared components

`apps/unified-pet` is the only supported firmware build. Use `sh scripts/build.sh`
from the repository root. Root `main/` holds historical standalone source still
used by regression tests. Never import it into the supported firmware or restore
it as a product build target.
Full calibration lives in `components/pet_touch_calibration`. Keep root calibration's `pet_touch/map` and
probe API unchanged; only new-app builds select the private touch store define.
Run canonical `sh tests/run_shared.sh <output-dir>` in the pinned SDK with
`PET_TLS_HOST_LIB` set to the existing real-host mbedTLS library cache, in addition
to root/app native and Node suites. Preserve vendor security fixes read-only.

## Host bridge (`bridge/`)

- `bridge/` is a host-side adapter, not another assistant/runtime. Each interaction has one explicit native Unified destination; the current fixed-session prototype must not become the product's scope ceiling. Broader routing uses supported host discovery/actions and existing authority, not multicast or silent retargeting.
- Companion-v1 credentials and the provider key stay host-side, outside Git, mode 0600; never in source, firmware, logs or chats.
- Model delegation is not authority to auto-send. Send a transcript once; never auto-replay an uncertain command.
- Stop audio only does not cancel the Unified run.
- Offline core test target (not a claim that it currently passes): `PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s bridge/tests -t bridge -v`
- Hardware and physical calls remain separately gated.

### What Unified allows a paired device, checked against Unified 0.114.5 and 0.116.0

Recheck `amplifier_web/device_pairing.py` `permits_companion` in the Unified release you target before changing any request; anything else answers 403. Unified can update itself and restart (0.114.5 to 0.116.0 on 21 November 2026, device-facing files unchanged): find the running release before a test.

- Session listing is `GET /api/sessions?view=observation` only. `GET /api/companion` answered 200 until Unified changed and 403 afterwards; every spoken request was then refused.
- Also allowed, in exactly these shapes: `POST /api/clients/attach` (`kind: native`, `protocolVersion: 1`), `GET /api/conversation/detail?part=messages`, `POST /api/sessions/<id>/commands` with `conversation.send` (`via: chat`, `preserveDraft: true`, `attachmentIds: []`).
- Older deployed gateways say "That conversation is busy" for any failed idle check. This checkout distinguishes positive activity from an inaccessible, unlisted or unknown state in running conversation mode; the latter reports "not sent". Neither case submits work.
- The bound conversation is listed only while its workspace folder is a registered Unified workspace.
- A dormant runtime can take more than a minute to accept the first request. The gateway can speak once during a slow send and once if the accepted request still has no answer, not periodic filler. The device stays in `asking` until acceptance; only a real reply puts it in `answering`.
- The gateway's render count requires nonquiet PCM received in the current local render window and sent to the device; backlogged PCM from another window cannot qualify. This is a transport heuristic, not evidence that the speaker played a matching, intelligible reply.
- While a voice call is open, poll the exact accepted request until its reply is ready; waiting for Unified isn't voice inactivity. Start the short reply retrieval window only on exact completion with a missing answer row. After playback, start a fresh listening interval. The total call cap and mic-off still close audio without replaying or cancelling accepted work.
- The gateway follows a Unified restart by itself (`host_restart_follow` in the event log). Its credential store has a single owner: a second process gets `auth_locked`.
- A spoken test must need Unified ("what is this chat's title"). The voice model answers general knowledge itself, and then nothing is sent.

## Current promises and historical prototype references

- `docs/CONTRACT.md`: product promises and agreement status;
  `docs/ARCHITECTURE.md`: component boundaries; `PROJECT-BRIEF.md`: delivery sequence and evidence.
- `PINS.md` records current facts. `contracts/` contains historical wire drafts.
  Read the shipped implementations and tests before changing the bridge protocol;
  current user corrections supersede stale product scope, not actual
  send/permission boundaries. Do not auto-load archives or evidence.
- Each promise has one home; link rather than restate. Requirements stated by
  the user are not permission to claim their approval of newly drafted wording.
- No conformance ledger, kit, pre-push guard or Converge manager is installed.
  An unrun check is "Can't check", never a pass.
- Current corrections must reach affected contributors; do not resume historical
  workers or replay old operations merely because a document was updated.
