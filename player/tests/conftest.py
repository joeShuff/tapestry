import pytest

from tapestry_player.daemon import Daemon
from tapestry_player.library import Refresh
from tapestry_player.state import PositionStore


class FakePlayer:
    """Stands in for mpv: records what the daemon asked for and reports a settable position."""

    def __init__(self):
        self.calls = []        # ("play", path, start) and ("stop",)
        self.pos = 0.0
        self.idle = False

    def play(self, path, start):
        self.calls.append(("play", path, start))
        self.idle = False

    def stop(self):
        self.calls.append(("stop",))

    def position(self):
        return self.pos

    def is_idle(self):
        return self.idle

    def close(self):
        pass

    @property
    def last_play(self):
        return next(c for c in reversed(self.calls) if c[0] == "play")


class FakeLibrary:
    """Local cache plus a scripted server answer per card."""

    def __init__(self):
        self.cache = {}        # uid -> Path
        self.answers = {}      # uid -> Refresh

    def cached(self, uid):
        return self.cache.get(uid)

    def refresh(self, uid):
        return self.answers.get(uid, Refresh("offline", self.cache.get(uid)))


class SyncPool:
    """Runs background work later, when the test says so, instead of on a thread."""

    def __init__(self):
        self.pending = []

    def submit(self, fn):
        self.pending.append(fn)

    def shutdown(self, **_):
        pass


class Harness:
    def __init__(self, tmp_path):
        self.player = FakePlayer()
        self.library = FakeLibrary()
        self.positions = PositionStore(tmp_path / "positions.json")
        self.daemon = Daemon(reader=None, library=self.library, player=self.player, positions=self.positions)
        self.daemon.pool = SyncPool()

    def present(self, uid, refresh=True):
        self.daemon._on_present(uid)
        if refresh:
            self.finish_refresh()

    def remove(self):
        self.daemon._on_removed()

    def finish_refresh(self):
        """Run queued server checks and deliver their results, as the main loop would."""
        pool = self.daemon.pool
        while pool.pending:
            pool.pending.pop(0)()
        while not self.daemon.events.empty():
            ev = self.daemon.events.get()
            self.daemon._on_refreshed(ev.uid, ev.data)


@pytest.fixture
def h(tmp_path):
    return Harness(tmp_path)


@pytest.fixture
def new_harness(tmp_path):
    """Another daemon on the same files, as after a restart."""
    return lambda: Harness(tmp_path)


@pytest.fixture
def audio(tmp_path):
    """Make a real file to stand in for cached audio (the daemon checks it exists on resume)."""
    def make(name):
        p = tmp_path / name
        p.write_bytes(b"audio")
        return p
    return make
