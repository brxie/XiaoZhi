"""Polish Chochliczka preset for XiaoZhi, using Edge speech and FFmpeg."""

import asyncio
from pathlib import Path
import subprocess

from core.providers.tts.edge import TTSProvider as EdgeTTSProvider


class TTSProvider(EdgeTTSProvider):
    async def text_to_speak(self, text, output_file):
        speech = await super().text_to_speak(text, None)
        # Match the audition: shift the 24 kHz voice slightly and brighten it.
        filters = (
            "asetrate=24600,aresample=24000,highpass=f=185,treble=g=2:f=3500,"
            "loudnorm=I=-17:TP=-1.5:LRA=8"
        )
        result = await asyncio.to_thread(
            subprocess.run,
            ["ffmpeg", "-hide_banner", "-loglevel", "error", "-f", "mp3", "-i", "pipe:0",
             "-af", filters, "-ac", "1", "-ar", "24000", "-b:a", "96k",
             "-f", "mp3", "pipe:1"],
            input=speech, capture_output=True, timeout=30,
        )
        if result.returncode or not result.stdout:
            raise RuntimeError(f"Chochliczka audio filter failed: {result.stderr.decode(errors='replace')}")
        if output_file is None:
            return result.stdout
        path = Path(output_file)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(result.stdout)
