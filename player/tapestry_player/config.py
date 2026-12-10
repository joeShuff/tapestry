"""Settings: defaults, overridden by a TOML file."""
import tomllib
from dataclasses import dataclass, field, fields
from pathlib import Path


@dataclass
class Config:
    server_url: str = "http://localhost:8080"
    data_dir: Path = Path("~/.local/share/tapestry")
    reader: str = "pn532"         # "pn532" or "stdin" (type card IDs, for testing)
    audio_device: str = "auto"    # "auto", "null" (no sound), or a name from `mpv --audio-device=help`
    volume: int = 70              # volume at start-up, 0-100
    max_volume: int = 100         # the volume buttons won't go above this
    volume_step: int = 5
    skip_seconds: float = 30.0    # skip buttons jump this far, or by a chapter when the file has chapters
    buttons: bool = False         # read the GPIO buttons (see SETUP.md for wiring)
    button_pins: dict = field(default_factory=dict)  # override pins, e.g. {volume_up = 5}; false turns one off
    shutdown_hold: float = 3.0    # seconds to hold the shutdown button
    shutdown_command: list = field(default_factory=lambda: ["sudo", "-n", "systemctl", "poweroff"])
    tag_misses: int = 3           # missed polls before a card counts as removed
    lookup_timeout: float = 3.0
    download_timeout: float = 30.0


def load_config(path: str | None) -> Config:
    cfg = Config()
    if path and Path(path).expanduser().exists():
        with open(Path(path).expanduser(), "rb") as f:
            data = tomllib.load(f)
        known = {f.name for f in fields(Config)}
        for key, value in data.items():
            if key not in known:
                raise ValueError(f"Unknown setting in config: {key}")
            setattr(cfg, key, value)
    cfg.data_dir = Path(cfg.data_dir).expanduser()
    cfg.server_url = cfg.server_url.rstrip("/")
    return cfg
