"""Card tracking: removing a card saves its place, putting it back resumes."""
from tapestry_player import daemon as daemon_mod
from tapestry_player.daemon import REWIND
from tapestry_player.library import Refresh
from tapestry_player.readers import PRESENT, Event


class NoCards:
    def events(self):
        return iter(())


def test_cached_card_plays_from_start(h, audio):
    a = audio("a.mp3")
    h.library.cache["A"] = a
    h.present("A")
    assert h.player.calls == [("play", a, 0.0)]


def test_remove_saves_position_and_stops(h, audio):
    h.library.cache["A"] = audio("a.mp3")
    h.present("A")
    h.player.pos = 42.0
    h.remove()
    assert h.positions.get("A") == 42.0
    assert h.player.calls[-1] == ("stop",)
    assert h.daemon.paused


def test_remove_twice_does_not_stop_again(h, audio):
    h.library.cache["A"] = audio("a.mp3")
    h.present("A")
    h.remove()
    h.remove()
    assert h.player.calls.count(("stop",)) == 1


def test_replace_resumes_with_rewind(h, audio):
    a = audio("a.mp3")
    h.library.cache["A"] = a
    h.present("A")
    h.player.pos = 42.0
    h.remove()
    h.present("A")
    assert h.player.last_play == ("play", a, 42.0 - REWIND)
    assert not h.daemon.paused


def test_resume_near_start_is_clamped_to_zero(h, audio):
    h.library.cache["A"] = audio("a.mp3")
    h.present("A")
    h.player.pos = 1.0
    h.remove()
    h.present("A")
    assert h.player.last_play[2] == 0.0


def test_present_same_card_while_playing_does_not_restart(h, audio):
    h.library.cache["A"] = audio("a.mp3")
    h.present("A")
    h.present("A")
    assert [c[0] for c in h.player.calls] == ["play"]


def test_swapping_cards_saves_old_and_resumes_new(h, audio):
    a, b = audio("a.mp3"), audio("b.mp3")
    h.library.cache.update(A=a, B=b)
    h.positions.set("B", 100.0)
    h.present("A")
    h.player.pos = 30.0
    h.present("B")  # placed straight on without a removal in between
    assert h.positions.get("A") == 30.0
    assert h.player.last_play == ("play", b, 100.0 - REWIND)
    h.player.pos = 120.0
    h.present("A")
    assert h.positions.get("B") == 120.0
    assert h.player.last_play == ("play", a, 30.0 - REWIND)


def test_position_survives_restart(h, audio, new_harness):
    a = audio("a.mp3")
    h.library.cache["A"] = a
    h.present("A")
    h.player.pos = 75.5
    h.remove()
    # A fresh daemon (new process) reading the same positions file picks up where we left off.
    h2 = new_harness()
    h2.library.cache["A"] = a
    h2.present("A")
    assert h2.player.last_play == ("play", a, 75.5 - REWIND)


def test_quitting_saves_position(h, audio):
    h.library.cache["A"] = audio("a.mp3")
    h.player.pos = 12.0
    h.daemon.events.put(Event(PRESENT, "A"))
    h.daemon.reader = NoCards()  # its events run out at once, so run() quits after the card
    h.daemon.run()
    assert h.player.last_play[0] == "play"
    assert h.positions.get("A") == 12.0


def test_finished_card_forgets_position(h, audio, monkeypatch):
    h.library.cache["A"] = audio("a.mp3")
    h.positions.set("A", 50.0)
    h.present("A")
    h.player.idle = True
    monkeypatch.setattr(daemon_mod.time, "monotonic", lambda: h.daemon.started + 3)
    h.daemon._tick()
    assert h.positions.get("A") == 0.0
    assert h.daemon.loaded is None


def test_idle_right_after_start_is_not_finished(h, audio, monkeypatch):
    h.library.cache["A"] = audio("a.mp3")
    h.positions.set("A", 50.0)
    h.present("A")
    h.player.idle = True  # mpv is still loading the file
    monkeypatch.setattr(daemon_mod.time, "monotonic", lambda: h.daemon.started + 1)
    h.daemon._tick()
    assert h.positions.get("A") == 50.0
    assert h.daemon.loaded == "A"


# ---- server check results --------------------------------------------------

def test_nothing_cached_waits_for_download_then_plays(h, audio):
    a = audio("a.mp3")
    h.library.answers["A"] = Refresh("ok", a)
    h.present("A", refresh=False)
    assert h.player.calls == []
    assert h.daemon.waiting == "A"
    h.finish_refresh()
    assert h.player.calls == [("play", a, 0.0)]


def test_card_removed_before_download_finishes_does_not_play(h, audio):
    h.library.answers["A"] = Refresh("ok", audio("a.mp3"))
    h.present("A", refresh=False)
    h.remove()
    h.finish_refresh()
    assert h.player.calls == []


def test_offline_with_nothing_cached_plays_nothing(h):
    h.present("A")
    assert h.player.calls == []


def test_unknown_card_stops_and_forgets_position(h, audio):
    h.library.cache["A"] = audio("a.mp3")
    h.library.answers["A"] = Refresh("unknown")
    h.positions.set("A", 50.0)
    h.present("A")
    assert h.player.calls[-1] == ("stop",)
    assert h.daemon.loaded is None
    assert h.positions.get("A") == 0.0


def test_changed_audio_while_playing_restarts_new_version(h, audio):
    old, new = audio("old.mp3"), audio("new.mp3")
    h.library.cache["A"] = old
    h.positions.set("A", 50.0)
    h.library.answers["A"] = Refresh("ok", new, changed=True)
    h.present("A")
    assert h.player.calls == [("play", old, 50.0 - REWIND), ("play", new, 0.0)]
    assert h.positions.get("A") == 0.0


def test_changed_audio_while_removed_is_used_on_resume(h, audio):
    old, new = audio("old.mp3"), audio("new.mp3")
    h.library.cache["A"] = old
    h.present("A")
    h.player.pos = 40.0
    h.remove()
    h.library.answers["A"] = Refresh("ok", new, changed=True)
    h.present("A", refresh=False)            # resumes the old file straight away...
    h.remove()
    h.finish_refresh()                       # ...then the server says it changed while the card is off
    assert h.daemon.loaded_path == new
    h.present("A", refresh=False)
    assert h.player.last_play == ("play", new, 0.0)


def test_unchanged_audio_does_not_restart(h, audio):
    a = audio("a.mp3")
    h.library.cache["A"] = a
    h.library.answers["A"] = Refresh("ok", a, changed=False)
    h.present("A")
    assert [c[0] for c in h.player.calls] == ["play"]
