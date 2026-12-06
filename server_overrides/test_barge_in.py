"""Exercise the real receive/abort handlers without a live device or model calls.

Run inside the XiaoZhi container, passing the receive handler file to test.
"""
import asyncio
import importlib.util
import json
import sys
from types import SimpleNamespace


class Logger:
    def bind(self, **kwargs):
        return self

    def info(self, message):
        pass


def load_handler(path):
    spec = importlib.util.spec_from_file_location("barge_in_test_handler", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


async def exercise(handler, mode, aec, speaking, voice, expect_abort, repeat=False):
    events = []

    async def send(payload):
        message = json.loads(payload)
        assert message == {"type": "tts", "state": "stop", "session_id": "test"}
        events.append("tts_stop")

    async def receive_audio(conn, frame, have_voice):
        assert frame == b"frame"
        assert have_voice == voice
        events.append("asr_receive")

    def clear_queues():
        events.append("queues_cleared")

    def clear_speak_status():
        conn.client_is_speaking = False
        events.append("speaking_cleared")

    conn = SimpleNamespace(
        vad=SimpleNamespace(is_vad=lambda conn, frame: voice),
        just_woken_up=False,
        client_aec=aec,
        client_is_speaking=speaking,
        client_listen_mode=mode,
        client_abort=False,
        close_after_chat=False,
        last_activity_time=0,
        session_id="test",
        logger=Logger(),
        websocket=SimpleNamespace(send=send),
        asr=SimpleNamespace(receive_audio=receive_audio),
        clear_queues=clear_queues,
        clearSpeakStatus=clear_speak_status,
    )
    await handler.handleAudioMessage(conn, b"frame")
    if expect_abort:
        assert events == ["queues_cleared", "tts_stop", "speaking_cleared", "asr_receive"], events
        assert conn.client_abort is True
        assert conn.client_is_speaking is False
    else:
        assert events == ["asr_receive"], events
        assert conn.client_abort is False
    if repeat:
        await handler.handleAudioMessage(conn, b"frame")
        assert events.count("tts_stop") == 1, events
        assert events[-1] == "asr_receive"


async def main(handler):
    cases = [
        ("device AEC realtime interruption", "realtime", False, True, True, True),
        ("existing server AEC interruption", "auto", True, True, True, True),
        ("manual mode with server AEC", "manual", True, True, True, False),
        ("manual mode without server AEC", "manual", False, True, True, False),
        ("ordinary auto mode", "auto", False, True, True, False),
        ("silence during realtime playback", "realtime", False, True, False, False),
        ("speech without active playback", "realtime", False, False, True, False),
    ]
    for name, mode, aec, speaking, voice, expect_abort in cases:
        await exercise(handler, mode, aec, speaking, voice, expect_abort)
        print("PASS:", name)
    await exercise(handler, "realtime", False, True, True, True, repeat=True)
    print("PASS: repeated speech does not send duplicate stop messages")


if __name__ == "__main__":
    # Import before asyncio.run: XiaoZhi logging may initialize config synchronously.
    sys.path.insert(0, "/opt/xiaozhi-esp32-server")
    handler = load_handler(sys.argv[1])
    asyncio.run(main(handler))
