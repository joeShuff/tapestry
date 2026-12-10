"""Physical buttons on the Pi's GPIO pins.

Each button connects a GPIO pin to ground; the Pi's internal pull-ups do the rest, so no resistors
are needed. Presses become Event('button', action) on the daemon's queue, alongside card events.
"""
import logging

from .readers import BUTTON, Event

log = logging.getLogger(__name__)
PLAY_PAUSE, SKIP_BACK, SKIP_FORWARD, VOLUME_DOWN, VOLUME_UP, SHUTDOWN = (
    "play_pause", "skip_back", "skip_forward", "volume_down", "volume_up", "shutdown")
ACTIONS = (PLAY_PAUSE, SKIP_BACK, SKIP_FORWARD, VOLUME_DOWN, VOLUME_UP, SHUTDOWN)
DEFAULT_PINS = {  # BCM numbers. These avoid the PN532 (I2C: 2, 3) and the amp (I2S: 18, 19, 20, 21).
    PLAY_PAUSE: 17,
    SKIP_BACK: 27,
    SKIP_FORWARD: 22,
    VOLUME_DOWN: 23,
    VOLUME_UP: 24,
    SHUTDOWN: 26,
}


def resolve_pins(overrides: dict) -> dict:
    """Defaults merged with the config's [button_pins]; false switches a button off."""
    unknown = set(overrides) - set(ACTIONS)
    if unknown:
        raise ValueError(f"Unknown button in [button_pins]: {', '.join(sorted(unknown))}")
    pins = {**DEFAULT_PINS, **overrides}
    return {action: pin for action, pin in pins.items() if pin is not False}


class GpioButtons:
    def __init__(self, pins: dict, shutdown_hold: float = 3.0):
        from gpiozero import Button  # only needed on the Pi

        self.buttons = []
        self.handlers = {}
        for action, pin in pins.items():
            if action == SHUTDOWN:  # hold, so a bump doesn't turn the player off
                b = Button(pin, bounce_time=0.05, hold_time=shutdown_hold)
                b.when_held = self._send(action)
            elif action in (VOLUME_DOWN, VOLUME_UP):  # press for one step, hold to keep going
                b = Button(pin, bounce_time=0.05, hold_time=0.4, hold_repeat=True)
                b.when_pressed = b.when_held = self._send(action)
            else:
                b = Button(pin, bounce_time=0.05)
                b.when_pressed = self._send(action)
            self.buttons.append(b)
        self.put = None
        log.info("Buttons ready: %s", ", ".join(f"{a}=GPIO{p}" for a, p in pins.items()))

    def start(self, put) -> None:
        """Send presses to `put` (the daemon's queue.put) from now on."""
        self.put = put

    def _send(self, action):
        def handler():
            if self.put:
                self.put(Event(BUTTON, action))
        return handler

    def close(self) -> None:
        for b in self.buttons:
            b.close()


if __name__ == "__main__":  # hardware check: python -m tapestry_player.controls [config.toml]
    import signal
    import sys
    from .config import load_config
    logging.basicConfig(level=logging.INFO)
    cfg = load_config(sys.argv[1] if len(sys.argv) > 1 else "config.toml")
    buttons = GpioButtons(resolve_pins(cfg.button_pins), cfg.shutdown_hold)
    buttons.start(lambda event: print(event.uid, flush=True))
    print("Press each button. Ctrl+C quits.", flush=True)
    signal.pause()
