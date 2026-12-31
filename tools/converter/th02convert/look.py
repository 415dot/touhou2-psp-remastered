"""The look of 415dot.com, a DS Lite in pearl and silver, for the setup window."""

import json
import os
import sys
import tkinter as tk
import tkinter.font
from pathlib import Path

ASSETS = Path(__file__).with_name("assets")
PIXEL = "DotGothic16"
PLAIN = "Segoe UI" if sys.platform == "win32" else "Helvetica"

# Pairs are gradients from top to bottom.
LIGHT = {
    "bar": ("#405966", "#263e4b"), "bar_text": "#ffffff",
    "header": ("#ffffff", "#edf0ee"), "ink": "#303538", "quiet": "#52616e",
    "blue": "#294bb0", "page": "#f5f6f5", "grid": "#e9edeb",
    "hinge": ("#c3c9c9", "#fafbfa", "#a5afb4"), "hinge_edge": "#a9b1b5",
    "joint": ("#bac3c5", "#e5eaea", "#a2aeb2"), "joint_edge": "#8d999f",
    "panel": "#ffffff", "panel_edge": "#909da4", "shadow": "#d4d9da",
    "strip": ("#fcfcfb", "#e2e6e5"), "strip_edge": "#a6afb5", "strip_text": "#45525b",
    "field": "#ffffff", "field_edge": "#9ca9b3", "off": "#edf1f3",
    "button": ("#fafbf9", "#e5e9e7"), "button_edge": "#8f9aa1",
    "button_text": "#35414b", "button_light": "#ffffff", "button_dark": "#d2d9da",
    "primary": ("#ffffff", "#dbe5f8"), "primary_edge": "#667da6",
    "primary_text": "#243f7a", "primary_dark": "#b9c9e6",
    "hover": "#f8faff", "hover_edge": "#5678b5", "hover_text": "#223c8a",
    "off_text": "#69757d", "track": "#e5e9e7", "fill": ("#5d7fd6", "#294bb0"),
}
DARK = {
    "bar": ("#405966", "#263e4b"), "bar_text": "#ffffff",
    "header": ("#303b46", "#252e37"), "ink": "#edf2f8", "quiet": "#becbd9",
    "blue": "#b5cbff", "page": "#1d252d", "grid": "#212a33",
    "hinge": ("#2c3742", "#53667b", "#1a2634"), "hinge_edge": "#647587",
    "joint": ("#35424f", "#647587", "#252e37"), "joint_edge": "#8094ab",
    "panel": "#252d35", "panel_edge": "#647587", "shadow": "#10171e",
    "strip": ("#35424f", "#2c3742"), "strip_edge": "#647587", "strip_text": "#edf2f8",
    "field": "#16212b", "field_edge": "#8da0b6", "off": "#1d252d",
    "button": ("#3a4858", "#2b3745"), "button_edge": "#8094ab",
    "button_text": "#edf2f8", "button_light": "#53667b", "button_dark": "#1a2634",
    "primary": ("#41597f", "#344b70"), "primary_edge": "#98b3e6",
    "primary_text": "#e5edff", "primary_dark": "#22334f",
    "hover": "#405877", "hover_edge": "#b5cbff", "hover_text": "#ffffff",
    "off_text": "#93a2b2", "track": "#16212b", "fill": ("#c9d9ff", "#8fabe8"),
}


def load_font():
    """Only this program gets to see the font. Nothing is installed."""
    if sys.platform == "win32":
        import ctypes
        private = 0x10
        ctypes.windll.gdi32.AddFontResourceExW(
            str(ASSETS / "DotGothic16-Latin.ttf"), private, 0
        )


class Lettering:
    """Pixel text. Sharp wherever one drawn pixel fills whole pixels of the screen."""

    def __init__(self, factor):
        self.factor = factor
        self.pixels = json.loads((ASSETS / "pixels.json").read_text("utf-8"))
        self.images = {}
        self.fonts = {
            size: tkinter.font.Font(family=PIXEL, size=-round(16 * size * factor))
            for size in (1, 2)
        }

    def draw(self, canvas, x, y, text, color, size=1, anchor="w", tags=()):
        """[size] is 1 or 2."""
        if self.factor != int(self.factor):
            return canvas.create_text(
                x, y, text=text, fill=color, font=self.fonts[size], anchor=anchor, tags=tags
            )
        times = size * int(self.factor)
        key = text, color, times
        if key not in self.images:
            self.images[key] = self.picture(text, color, times)
        if anchor == "center":  # Never between two pixels.
            x, anchor = x - self.images[key].width() // 2, "w"
        return canvas.create_image(
            x, y - self.images[key].height() // 2, image=self.images[key],
            anchor=anchor.replace("w", "nw").replace("e", "ne"), tags=tags,
        )

    def picture(self, text, color, times):
        letters = [self.pixels.get(letter, self.pixels["?"]) for letter in text]
        rows = []
        for line in zip(*letters):
            bits = "".join(cell * times for cell in "".join(line))
            width = len(bits)
            bits += "." * (-width % 8)
            rows += [[
                int(bits[at:at + 8][::-1].replace("X", "1").replace(".", "0"), 2)
                for at in range(0, len(bits), 8)
            ]] * times
        data = ",".join(str(byte) for row in rows for byte in row)
        return tk.BitmapImage(
            foreground=color, background="",
            data=f"#define t_width {width}\n#define t_height {len(rows)}\n"
            f"static char t_bits[] = {{ {data} }};",
        )


def play_chime():
    if sys.platform == "win32":
        import winsound
        winsound.PlaySound(
            str(ASSETS / "chime.wav"),
            winsound.SND_FILENAME | winsound.SND_ASYNC | winsound.SND_NODEFAULT,
        )


def settings_file():
    if sys.platform == "win32":
        place = os.environ.get("APPDATA", Path.home())
    else:
        place = os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config")
    return Path(place) / "Touhou2Setup" / "settings.json"


def load_dark():
    try:
        return json.loads(settings_file().read_text("utf-8")).get("dark") is True
    except (OSError, ValueError, AttributeError):
        return False


def save_dark(dark):
    try:
        settings_file().parent.mkdir(parents=True, exist_ok=True)
        settings_file().write_text(json.dumps({"dark": dark}), "utf-8")
    except OSError:  # Then the next start is light again.
        pass


def blend(colors, at):
    """The color at [at], from 0 to 1, of a gradient."""
    place = min(max(at, 0), 1) * (len(colors) - 1)
    first = min(int(place), len(colors) - 2)
    part = place - first
    a, b = (
        [int(color[i:i + 2], 16) for i in (1, 3, 5)] for color in colors[first:first + 2]
    )
    return "#" + "".join(f"{round(x + (y - x) * part):02x}" for x, y in zip(a, b))


def gradient(canvas, x0, y0, x1, y1, colors, **more):
    for y in range(y0, y1):
        canvas.create_line(
            x0, y, x1, y, fill=blend(colors, (y - y0) / max(1, y1 - y0 - 1)), **more
        )


def shorten(text, font, width):
    """Cuts the middle out of text that is too long, because paths end with the news."""
    if font.measure(text) <= width:
        return text
    keep = len(text)
    while keep > 4 and font.measure(text[:keep // 2] + "…" + text[-(keep // 2):]) > width:
        keep -= 2
    return text[:keep // 2] + "…" + text[-(keep // 2):]


class Button(tk.Canvas):
    """The website's button. Works with the mouse, Tab, Space and Enter."""

    def __init__(self, window, text, command, width, primary=False, height=42):
        self.scale = window.scale
        self.width, self.height = self.scale(width), self.scale(height)
        super().__init__(
            window.root, width=self.width, height=self.height, highlightthickness=0,
            borderwidth=0, takefocus=1, cursor="hand2",
        )
        self.window, self.command, self.primary = window, command, primary
        self.text, self.enabled = text, True
        self.over = self.down = self.focused = False
        for event, name, value in (
            ("<Enter>", "over", True), ("<Leave>", "over", False),
            ("<FocusIn>", "focused", True), ("<FocusOut>", "focused", False),
        ):
            self.bind(event, lambda _, name=name, value=value: self.change(name, value))
        self.bind("<ButtonPress-1>", lambda _: self.change("down", True))
        self.bind("<ButtonRelease-1>", self.release)
        for key in ("<space>", "<Return>"):
            self.bind(key, lambda _: self.press())

    def change(self, name, value):
        setattr(self, name, value)
        self.paint()

    def release(self, event):
        inside = 0 <= event.x < self.width and 0 <= event.y < self.height
        pressed, self.down = self.down, False
        self.paint()
        if pressed and inside:
            self.press()

    def press(self):
        if self.enabled:
            self.command()

    def set(self, text=None, enabled=None):
        self.text = self.text if text is None else text
        self.enabled = self.enabled if enabled is None else enabled
        self["cursor"] = "hand2" if self.enabled else "arrow"
        self["takefocus"] = int(self.enabled)
        self.paint()

    def paint(self):
        colors, w, h, one = self.window.colors, self.width, self.height, self.scale(1)
        kind = "primary" if self.primary else "button"
        face, edge, ink = colors[kind], colors[kind + "_edge"], colors[kind + "_text"]
        dark = colors[kind + "_dark"]
        if not self.enabled:
            face, ink, dark = (colors["off"],) * 2, colors["off_text"], colors["off"]
        elif self.over:
            face, edge, ink = (colors["hover"],) * 2, colors["hover_edge"], colors["hover_text"]
        self.delete("all")
        self["bg"] = edge
        gradient(self, one, one, w - one, h - one, face)
        down = self.down and self.enabled
        if down:
            self.create_rectangle(one, one, w - one, 3 * one, fill=dark, width=0)
        elif self.enabled:
            self.create_rectangle(one, one, w - one, 2 * one, fill=colors["button_light"], width=0)
            self.create_rectangle(one, h - 4 * one, w - one, h - one, fill=dark, width=0)
        if self.focused and self.enabled:
            self.create_rectangle(
                one, one, w - one - 1, h - one - 1, outline=colors["blue"], width=2 * one
            )
        self.window.letters.draw(
            self, w // 2, h // 2 - (0 if down else one), self.text, ink, anchor="center"
        )
