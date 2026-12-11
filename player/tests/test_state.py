from tapestry_player.state import PositionStore


def test_unknown_card_starts_at_zero(tmp_path):
    assert PositionStore(tmp_path / "p.json").get("A") == 0.0


def test_set_rounds_and_persists(tmp_path):
    path = tmp_path / "p.json"
    PositionStore(path).set("A", 12.345)
    assert PositionStore(path).get("A") == 12.3


def test_clear_persists(tmp_path):
    path = tmp_path / "p.json"
    store = PositionStore(path)
    store.set("A", 5)
    store.clear("A")
    assert PositionStore(path).get("A") == 0.0


def test_corrupt_file_is_ignored(tmp_path):
    path = tmp_path / "p.json"
    path.write_text("{not json")
    assert PositionStore(path).get("A") == 0.0


def test_no_temp_file_left_behind(tmp_path):
    PositionStore(tmp_path / "p.json").set("A", 1)
    assert [p.name for p in tmp_path.iterdir()] == ["p.json"]
