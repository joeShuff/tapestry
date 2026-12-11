import pytest
from fastapi.testclient import TestClient

from app import config
from app.main import create_app


@pytest.fixture
def client(tmp_path, monkeypatch):
    """A fresh server with its own empty database and audio folder."""
    monkeypatch.setattr(config, "DATA_DIR", tmp_path)
    monkeypatch.setattr(config, "AUDIO_DIR", tmp_path / "audio")
    monkeypatch.setattr(config, "DB_PATH", tmp_path / "server.db")
    with TestClient(create_app()) as c:
        yield c


@pytest.fixture
def upload(client):
    def do(data=b"ID3 fake audio", filename="story.mp3", title=""):
        r = client.post("/api/v1/files", files={"file": (filename, data)}, data={"title": title})
        assert r.status_code == 201, r.text
        return r.json()
    return do
