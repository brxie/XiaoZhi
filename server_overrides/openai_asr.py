"""XiaoZhi OpenAI ASR adapter with configurable transcription language hints."""
import os
import time
from typing import List, Optional, Tuple

import requests

from config.logger import setup_logging
from core.providers.asr.base import ASRProviderBase
from core.providers.asr.dto.dto import InterfaceType

TAG = __name__
logger = setup_logging()


class ASRProvider(ASRProviderBase):
    def __init__(self, config: dict, delete_audio_file: bool):
        self.interface_type = InterfaceType.NON_STREAM
        self.api_key = config.get("api_key")
        self.api_url = config.get("base_url")
        self.model = config.get("model_name")
        self.output_dir = config.get("output_dir", "tmp/")
        self.delete_audio_file = delete_audio_file
        self.language = config.get("language")
        self.languages = config.get("languages") or []
        self.prompt = config.get("prompt")
        self.request_timeout = float(config.get("timeout", 60))
        os.makedirs(self.output_dir, exist_ok=True)

    def requires_file(self) -> bool:
        return True

    async def speech_to_text(
        self, opus_data: List[bytes], session_id: str, artifacts=None
    ) -> Tuple[Optional[str], Optional[str]]:
        file_path = None
        try:
            if artifacts is None:
                return "", None
            file_path = artifacts.file_path
            data = {"model": self.model}
            if self.model.startswith("gpt-transcribe"):
                languages = self.languages or ([self.language] if self.language else [])
                if languages:
                    data["languages[]"] = languages
            else:
                language = self.language or (self.languages[0] if self.languages else None)
                if language:
                    data["language"] = language
            if self.prompt:
                data["prompt"] = self.prompt

            start_time = time.time()
            with open(file_path, "rb") as audio_file:
                response = requests.post(
                    self.api_url,
                    files={"file": audio_file},
                    data=data,
                    headers={"Authorization": f"Bearer {self.api_key}"},
                    timeout=self.request_timeout,
                )
            logger.bind(tag=TAG).debug(
                f"Transcription completed in {time.time() - start_time:.3f}s; "
                f"HTTP status {response.status_code}"
            )
            response.raise_for_status()
            return response.json().get("text", ""), file_path
        except Exception as error:
            logger.bind(tag=TAG).error(f"Speech recognition failed: {error}")
            return "", file_path
