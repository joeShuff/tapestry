"""Offline cache: cards keep playing from disk when the server is away."""
import hashlib
import json

import pytest

from tapestry_player.library import DownloadError, Library, ServerUnavailable


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


class FakeClient:
    """Pretends to be the server. `files` maps uid -> bytes; `offline` makes every call fail."""

    def __init__(self):
        self.files = {}
        self.offline = False
        self.corrupt = False
        self.downloads = 0

    def lookup(self, uid):
        if self.offline:
            raise ServerUnavailable("no route to host")
        data = self.files.get(uid)
        if data is None:
            return None
        return {"uid": uid, "label": "", "file": {
            "title": f"Story {uid}", "filename": f"{uid}.MP3", "size": len(data),
            "sha256": sha(data), "download_url": f"/dl/{uid}"}}

    def download(self, url, dest, expected_sha256):
        if self.offline:
            raise ServerUnavailable("connection reset")
        if self.corrupt:
            raise DownloadError("hash mismatch")
        self.downloads += 1
        dest.write_bytes(self.files[url.rsplit("/", 1)[1]])


@pytest.fixture
def client():
    return FakeClient()


@pytest.fixture
def lib(client, tmp_path):
    return Library(client, tmp_path)


def test_refresh_downloads_and_caches(lib, client):
    client.files["A"] = b"one"
    r = lib.refresh("A")
    assert r.status == "ok" and not r.changed
    assert r.path.read_bytes() == b"one"
    assert r.path.name == sha(b"one") + ".mp3"
    assert lib.cached("A") == r.path


def test_cache_survives_restart(lib, client, tmp_path):
    client.files["A"] = b"one"
    path = lib.refresh("A").path
    assert Library(client, tmp_path).cached("A") == path


def test_offline_falls_back_to_cache(lib, client):
    client.files["A"] = b"one"
    path = lib.refresh("A").path
    client.offline = True
    r = lib.refresh("A")
    assert (r.status, r.path) == ("offline", path)
    assert lib.cached("A") == path


def test_offline_with_nothing_cached(lib, client):
    client.offline = True
    r = lib.refresh("A")
    assert (r.status, r.path) == ("offline", None)


def test_download_failure_keeps_old_audio(lib, client):
    client.files["A"] = b"one"
    old = lib.refresh("A").path
    client.files["A"] = b"two"
    client.corrupt = True
    r = lib.refresh("A")
    assert (r.status, r.path) == ("error", old)
    assert lib.cached("A") == old


def test_unchanged_audio_is_not_downloaded_again(lib, client):
    client.files["A"] = b"one"
    lib.refresh("A")
    r = lib.refresh("A")
    assert client.downloads == 1 and not r.changed


def test_changed_audio_replaces_old_file(lib, client):
    client.files["A"] = b"one"
    old = lib.refresh("A").path
    client.files["A"] = b"two"
    r = lib.refresh("A")
    assert r.status == "ok" and r.changed
    assert r.path.read_bytes() == b"two"
    assert not old.exists()


def test_unknown_card_is_dropped_from_cache(lib, client, tmp_path):
    client.files["A"] = b"one"
    path = lib.refresh("A").path
    del client.files["A"]
    r = lib.refresh("A")
    assert (r.status, r.path) == ("unknown", None)
    assert lib.cached("A") is None
    assert not path.exists()
    assert json.loads((tmp_path / "index.json").read_text()) == {}


def test_shared_audio_is_stored_once_and_kept_while_used(lib, client):
    client.files["A"] = client.files["B"] = b"same"
    pa, pb = lib.refresh("A").path, lib.refresh("B").path
    assert pa == pb and client.downloads == 1
    del client.files["A"]
    lib.refresh("A")
    assert lib.cached("B") == pb and pb.exists()


def test_deleted_audio_file_is_not_reported_as_cached(lib, client):
    client.files["A"] = b"one"
    lib.refresh("A").path.unlink()
    assert lib.cached("A") is None


def test_corrupt_index_starts_empty(client, tmp_path):
    (tmp_path / "index.json").write_text("garbage")
    assert Library(client, tmp_path).cached("A") is None


# ---- ServerClient against a fake HTTP session ------------------------------

import requests

from tapestry_player.library import ServerClient


class FakeResponse:
    def __init__(self, status=200, body=b"", json_data=None):
        self.status_code, self.body, self._json = status, body, json_data

    def json(self):
        return self._json

    def raise_for_status(self):
        if self.status_code >= 400:
            raise requests.HTTPError(str(self.status_code))

    def iter_content(self, size):
        yield self.body

    def __enter__(self):
        return self

    def __exit__(self, *a):
        pass


class FakeSession:
    def __init__(self, response=None, error=None):
        self.response, self.error, self.urls = response, error, []

    def get(self, url, **_):
        self.urls.append(url)
        if self.error:
            raise self.error
        return self.response


def server_client(session):
    c = ServerClient("http://srv", 1, 1)
    c.http = session
    return c


def test_lookup_404_means_unknown():
    s = FakeSession(FakeResponse(404))
    assert server_client(s).lookup("A") is None
    assert s.urls == ["http://srv/api/v1/tokens/A"]


@pytest.mark.parametrize("session", [
    FakeSession(FakeResponse(503)),
    FakeSession(error=requests.ConnectionError("down")),
])
def test_lookup_server_down_is_unavailable(session):
    with pytest.raises(ServerUnavailable):
        server_client(session).lookup("A")


def test_download_checks_hash(tmp_path):
    dest = tmp_path / "x.mp3"
    server_client(FakeSession(FakeResponse(body=b"abc"))).download("/f", dest, sha(b"abc"))
    assert dest.read_bytes() == b"abc"


def test_download_bad_hash_leaves_nothing(tmp_path):
    dest = tmp_path / "x.mp3"
    with pytest.raises(DownloadError):
        server_client(FakeSession(FakeResponse(body=b"abc"))).download("/f", dest, sha(b"other"))
    assert list(tmp_path.iterdir()) == []


def test_download_network_error_leaves_nothing(tmp_path):
    with pytest.raises(ServerUnavailable):
        server_client(FakeSession(error=requests.ConnectionError("x"))).download("/f", tmp_path / "x", "h")
    assert list(tmp_path.iterdir()) == []
