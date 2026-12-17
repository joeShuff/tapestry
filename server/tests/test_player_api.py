"""The two endpoints the player calls: card lookup and audio download."""
import hashlib


def assign(client, uid, file_id, label=""):
    r = client.put(f"/api/v1/mappings/{uid}", json={"file_id": file_id, "label": label})
    assert r.status_code == 200, r.text
    return r.json()


def test_unknown_card_is_404_and_logged_for_portal(client):
    r = client.get("/api/v1/tokens/04A1B2C3")
    assert r.status_code == 404
    failed = client.get("/api/v1/failed").json()
    assert [(f["uid"], f["count"]) for f in failed] == [("04A1B2C3", 1)]
    client.get("/api/v1/tokens/04a1b2c3")
    assert client.get("/api/v1/failed").json()[0]["count"] == 2


def test_known_card_returns_file_info(client, upload):
    data = b"some audio bytes"
    f = upload(data, "bedtime.mp3", "Bedtime")
    assign(client, "04A1B2C3", f["id"], "Blue card")
    r = client.get("/api/v1/tokens/04A1B2C3")
    assert r.status_code == 200
    body = r.json()
    assert body["uid"] == "04A1B2C3"
    assert body["label"] == "Blue card"
    assert body["file"]["title"] == "Bedtime"
    assert body["file"]["filename"] == "bedtime.mp3"
    assert body["file"]["size"] == len(data)
    assert body["file"]["sha256"] == hashlib.sha256(data).hexdigest()
    assert body["file"]["download_url"] == f"/api/v1/files/{f['id']}/download"
    assert "stored" not in body["file"]


def test_card_ids_are_normalized(client, upload):
    f = upload()
    assign(client, "04:a1:b2:c3", f["id"])
    for raw in ("04A1B2C3", "04-a1-b2-c3", "04 A1 B2 C3"):
        assert client.get(f"/api/v1/tokens/{raw}").json()["uid"] == "04A1B2C3"


def test_invalid_card_id_is_400(client):
    assert client.get("/api/v1/tokens/!!").status_code == 400
    assert client.get("/api/v1/failed").json() == []


def test_assigning_clears_failed_scan(client, upload):
    client.get("/api/v1/tokens/04A1B2C3")
    assign(client, "04A1B2C3", upload()["id"])
    assert client.get("/api/v1/failed").json() == []


def test_unassigned_card_is_unknown_again(client, upload):
    assign(client, "04A1B2C3", upload()["id"])
    assert client.delete("/api/v1/mappings/04A1B2C3").status_code == 204
    assert client.get("/api/v1/tokens/04A1B2C3").status_code == 404


def test_deleting_file_unmaps_its_cards(client, upload):
    f = upload()
    assign(client, "04A1B2C3", f["id"])
    assert client.delete(f"/api/v1/files/{f['id']}").status_code == 204
    assert client.get("/api/v1/tokens/04A1B2C3").status_code == 404


def test_download_returns_bytes_and_hash(client, upload):
    data = b"the actual audio"
    f = upload(data)
    assign(client, "04A1B2C3", f["id"])
    url = client.get("/api/v1/tokens/04A1B2C3").json()["file"]["download_url"]
    r = client.get(url)
    assert r.status_code == 200
    assert r.content == data
    assert r.headers["X-Content-SHA256"] == hashlib.sha256(data).hexdigest()
    assert r.headers["content-type"].startswith("audio/")


def test_download_missing_file_is_404(client):
    assert client.get("/api/v1/files/999/download").status_code == 404


def test_replacing_audio_changes_hash_so_players_redownload(client, upload):
    f = upload(b"version one")
    assign(client, "04A1B2C3", f["id"])
    before = client.get("/api/v1/tokens/04A1B2C3").json()["file"]
    r = client.put(f"/api/v1/files/{f['id']}/content", files={"file": ("v2.mp3", b"version two")})
    assert r.status_code == 200
    after = client.get("/api/v1/tokens/04A1B2C3").json()["file"]
    assert after["id"] == before["id"]
    assert after["sha256"] == hashlib.sha256(b"version two").hexdigest() != before["sha256"]
    assert client.get(after["download_url"]).content == b"version two"


def test_reassigning_card_points_to_new_file(client, upload):
    a, b = upload(b"a"), upload(b"b")
    assign(client, "04A1B2C3", a["id"])
    assign(client, "04A1B2C3", b["id"])
    assert client.get("/api/v1/tokens/04A1B2C3").json()["file"]["id"] == b["id"]


def test_assign_to_missing_file_is_404(client):
    r = client.put("/api/v1/mappings/04A1B2C3", json={"file_id": 999})
    assert r.status_code == 404


def test_unsupported_upload_is_415(client):
    r = client.post("/api/v1/files", files={"file": ("notes.txt", b"hi")})
    assert r.status_code == 415


def test_empty_upload_is_400(client):
    r = client.post("/api/v1/files", files={"file": ("empty.mp3", b"")})
    assert r.status_code == 400
