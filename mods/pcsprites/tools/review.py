"""The colour review's changes (pcs-review.json, saved by the review page: review_data.py, docs/REVIEW.md). Each set's
items: {"status": "ok" | "fix" | "", "note": "...", "edits": {"x,y": PC colour number, or null}}. null: clear (a PPV
picture, the goalie), or the cartridge's colour (the face-off close-up, the stand-up men: their pc_of colour)."""
import os, json
FILE = os.environ.get('PCS_REVIEW') or os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pcs-review.json')
_D = None
def data():
    global _D
    if _D is None:
        _D = json.load(open(FILE)).get('sets', {}) if os.path.exists(FILE) else {}
    return _D
def edits(s, item):
    """[(x, y, value or None)] for item (a string) of set s"""
    e = data().get(s, {}).get(str(item), {}).get('edits', {})
    return [(int(k.split(',')[0]), int(k.split(',')[1]), v) for k, v in e.items()]
