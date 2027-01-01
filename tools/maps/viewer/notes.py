"""The notes left on a map in the viewer: one JSON file each, and its picture.

They live next to the map, in <map>.notes/ (git-ignored: the pictures show the game's
textures). A note:
  id, status      "open" -> Claude answers -> "answered" -> the user marks it "ok" (or reopens it)
  kind            "pin" (a click on a surface) or "drawing" (strokes over the view)
  at, normal      the spot, in the map's units
  room, tex       what was clicked: the room's name and the texture's number (hex)
  camera          [x, y, z, yaw, pitch] when it was made
  strokes         [{colour, points: [[x, y], ...]}], in view heights from the middle of the screen
  thread          [{who: "user" or "claude", when, text}]
"""
import base64
import glob
import json
import os
import time


def folder(source):
    """maps/tower.py and maps/tower.map share maps/tower.notes."""
    base = os.path.splitext(source)[0] if os.path.exists(source) else \
        os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "maps", source.lower().replace(" ", "-"))
    return base + ".notes"


def _path(where, nid, ext="json"):
    return os.path.join(where, f"{int(nid):03d}.{ext}")


def load_all(where):
    out = []
    for p in sorted(glob.glob(os.path.join(where, "*.json"))):
        try:
            with open(p, encoding="utf-8") as f:
                out.append(json.load(f))
        except ValueError:          # being written right now: it comes with the next look
            pass
    return out


def stamp(where):
    """Changes when any note changes."""
    return ";".join(f"{os.path.basename(p)}:{os.stat(p).st_mtime_ns}" for p in sorted(glob.glob(os.path.join(where, "*.json"))))


def _save(where, note):
    p = _path(where, note["id"])
    with open(p + ".tmp", "w", encoding="utf-8") as f:
        json.dump(note, f, indent=1, ensure_ascii=False)
    os.replace(p + ".tmp", p)
    return note


def _message(who, text):
    return dict(who=who, when=time.strftime("%Y-%m-%d %H:%M"), text=text)


def create(where, data):
    os.makedirs(where, exist_ok=True)
    nid = max([n["id"] for n in load_all(where)], default=0) + 1
    note = {k: data.get(k) for k in ("kind", "at", "normal", "room", "tex", "camera", "strokes")}
    note.update(id=nid, status="open", thread=[_message("user", str(data.get("text", "")))])
    picture = data.get("picture") or ""
    if picture.startswith("data:image/png;base64,"):
        with open(_path(where, nid, "png"), "wb") as f:
            f.write(base64.b64decode(picture.split(",", 1)[1]))
    return _save(where, note)


def update(where, nid, who, text=None, status=None):
    with open(_path(where, nid), encoding="utf-8") as f:
        note = json.load(f)
    if text:
        note["thread"].append(_message(who, text))
        note["status"] = "answered" if who == "claude" else "open"
    if status in ("open", "answered", "ok"):
        note["status"] = status
    return _save(where, note)


def delete(where, nid):
    for ext in ("json", "png"):
        if os.path.exists(_path(where, nid, ext)):
            os.remove(_path(where, nid, ext))


def describe(n):
    """One note as text, for Claude."""
    at = ", ".join(f"{c:.0f}" for c in n["at"]) if n.get("at") else "-"
    head = f"#{n['id']} [{n['status']}] {n['kind']} at ({at}) room {n.get('room') or '-'} texture {n.get('tex') or '-'}"
    return "\n".join([head] + [f"    {t['who']}, {t['when']}: {t['text']}" for t in n["thread"]])
