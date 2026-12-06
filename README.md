# XiaoZhi customizations

This repository records changes for the Waveshare ESP32-S3-Touch-AMOLED-2.16 and a self-hosted XiaoZhi server. It contains source changes and instructions. Device backups, conversations, passwords, API keys, and the live database must be backed up privately.

<img src="docs/images/waveshare-esp32-s3-amoled-device.jpeg" alt="Waveshare ESP32-S3 AMOLED device displaying the turquoise face" width="480">

## Upstream versions

- Firmware: [78/xiaozhi-esp32](https://github.com/78/xiaozhi-esp32), v2.6.0, commit `4de00aed740595a8713b01f8332b9b2cf30685bc`.
- ESP-IDF: commit `1c8a2feb8132737d08425a00a05b729c861c32e6`, release/v6.1.
- Server: [xinnan-tech/xiaozhi-esp32-server](https://github.com/xinnan-tech/xiaozhi-esp32-server), manager-web source revision `3219a2803906d71e6613d1f9de6af2e41109ee14`. The Python container used `server_latest` (local image ID `sha256:cececd7752e00e044bf9f099751a140834053573bbe6dd55ecbcedcb20c19c25`). Retain a private image backup because this is a mutable tag.

## Firmware changes

The patch in `firmware/xiaozhi-v2.6.0.patch` adds a board-specific animated LVGL face on a black background, emotion mapping, blinking, gaze and speaking/listening animation. Mouth movement is simulated. `firmware/kawaii_face/` contains the renderer, original reference code, and its MIT license. Device-side acoustic echo cancellation is selected in the build script and server-side AEC is disabled.

To reconstruct the checkout, from the repository root:

```sh
git clone https://github.com/78/xiaozhi-esp32.git xiaozhi-esp32
git -C xiaozhi-esp32 checkout 4de00aed740595a8713b01f8332b9b2cf30685bc
git -C xiaozhi-esp32 apply --check ../firmware/xiaozhi-v2.6.0.patch
git -C xiaozhi-esp32 apply ../firmware/xiaozhi-v2.6.0.patch
cp -R firmware/kawaii_face xiaozhi-esp32/main/boards/waveshare/esp32-s3-touch-amoled-2.16/
```

Install the pinned ESP-IDF toolchain, then adapt `build_device_aec.sh` to the local Python installation and run it. The script builds but does not flash. Verify the partition table, take a private full-flash backup, and use the generated flash arguments before flashing. The device's NVS holds Wi-Fi and server settings.

## Server changes

- `receiveAudioHandle.py` allows realtime speech to interrupt playback with device-side AEC. `test_barge_in.py` covers interruption cases.
- `openai_asr.py` passes Polish language hints to OpenAI transcription.
- `chochliczka.py` applies FFmpeg effects to the Zofia Edge TTS voice.
- `summary/` patches the Java manager to use `max_completion_tokens` for GPT-5 summaries and titles and preserve prior memory on failures. The Docker build runs regression tests and verifies the original Java class hashes.
- The configured agent used Silero VAD, OpenAI `gpt-transcribe` with `pl`, GPT-5.4-mini for dialogue and summaries, function-call intent, local summary memory, text-only history, and Chochliczka with pitch +30 Hz and agent speed -10%. Model availability and billing depend on the provider.

On an ARM64 Docker host, `server_overrides/summary/build-image.sh` checks out the pinned server revision, builds the manager base image, verifies its relevant Java classes against the deployed version, and builds `xiaozhi-web:local-summary-fix-v1`. Its source dependency images are pinned to the original build's ARM64 digests. Network access is required. The deployed web image included a custom frontend build whose source was unavailable in the workspace; this rebuild uses the identified upstream frontend revision. The summary fixes are present and tested in the rebuilt image.

For deployment, follow upstream's all-in-one Docker Compose guide. Configure the manager API URL and secret privately, bind-mount the three Python overrides into their corresponding `core/handle`, `core/providers/asr`, and `core/providers/tts` paths, and select the patched web image. Configure providers, voice, agent settings, and reachable OTA/WebSocket URLs in the management console. Store API keys and passwords outside Git. Restart the affected services and verify voice, interruption, summary saving, and connection from the device.

The database, account settings, assistant prompt, chat transcripts, memory, network addresses, credentials and model files are private runtime state. This repository does not restore them.

## Updating

Review upstream changes before applying the firmware patch or replacing server files. The Java image deliberately refuses to build if its two original classes differ from the recorded version. Update and retest the patch when changing upstream versions.

The deployed Python container used these read-only bind mounts. Paths on the left are relative to the Compose project directory and can be copied from `server_overrides/`:

```yaml
- ./data/overrides/receiveAudioHandle_barge_in.py:/opt/xiaozhi-esp32-server/core/handle/receiveAudioHandle.py:ro
- ./data/overrides/openai_asr_polish.py:/opt/xiaozhi-esp32-server/core/providers/asr/openai.py:ro
- ./data/overrides/chochliczka.py:/opt/xiaozhi-esp32-server/core/providers/tts/chochliczka.py:ro
```

In the console, add an Edge-based TTS model with type `chochliczka`, voice `pl-PL-ZofiaNeural`, format `mp3`, rate `15`, pitch `30`, and volume `0`. Add the same voice to that model and select it for the agent. The agent speed `-10` overrides the model's rate. The server container requires `ffmpeg`. Select `gpt-transcribe` and language list `pl` for the OpenAI ASR model, and select the intended dialogue and summary models separately. Configure the local summary memory model and enable text history for the agent.

## Face designs

Only the **turquoise face** is implemented in the firmware and was flashed to the device. It responds to emotion and listening/speaking status, blinks and moves its gaze. The other three designs are preview-only mockups. Adding a selector or installing one of them requires firmware development.

| Turquoise — installed | Robot — mockup |
| --- | --- |
| ![Turquoise face preview](face_preview/screenshots/turquoise.png) | ![Robot face mockup](face_preview/screenshots/robot.png) |

| Anime — mockup | Pixel art — mockup |
| --- | --- |
| ![Anime face mockup](face_preview/screenshots/anime.png) | ![Pixel art face mockup](face_preview/screenshots/pixel-art.png) |

These are generated images rather than photos of the physical screen. See the [face preview README](face_preview/README.md) for the renderer, animation sequence and instructions to generate the comparison GIFs.
