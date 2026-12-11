from tapestry_player.readers import PRESENT, REMOVED, TagTracker


def feed(tracker, polls):
    return [(e.kind, e.uid) for e in map(tracker.update, polls) if e]


def test_card_placed_and_removed_after_misses():
    t = TagTracker(misses=3)
    assert feed(t, ["A", "A", None, None, None]) == [(PRESENT, "A"), (REMOVED, None)]


def test_brief_dropout_is_not_a_removal():
    t = TagTracker(misses=3)
    assert feed(t, ["A", None, None, "A", None, None, "A"]) == [(PRESENT, "A")]


def test_second_tag_flicker_is_ignored():
    t = TagTracker(misses=3)
    assert feed(t, ["A", "B", "A", "B", "A"]) == [(PRESENT, "A")]


def test_direct_swap_switches_card():
    t = TagTracker(misses=3)
    assert feed(t, ["A", "B", "B", "B"]) == [(PRESENT, "A"), (PRESENT, "B")]
