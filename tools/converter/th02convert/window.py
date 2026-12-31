"""The converter as a window, for everyone who does not like command lines."""

import os
import queue
import subprocess
import sys
import threading
import tkinter as tk
import tkinter.font
import traceback
import webbrowser
from pathlib import Path
from tkinter import filedialog, messagebox

from . import ConvertError, install, look

WIDTH, HEIGHT = 760, 728
LEFT, RIGHT = 26, 734
WEBSITE = "https://415dot.com"


class Cancelled(Exception):
    pass


class Window:
    def __init__(self, convert):
        self.convert = convert
        self.messages = queue.Queue()
        self.cancel = threading.Event()
        self.busy = False
        self.newer = None
        self.root = root = tk.Tk()
        root.withdraw()
        root.title("Touhou 2 PSP Setup")
        # As large as the screen's setting asks for, if that fits on it.
        self.factor = min(
            root.winfo_fpixels("1i") / 96, (root.winfo_screenheight() - 90) / HEIGHT
        )
        look.load_font()
        self.letters = look.Lettering(self.factor)
        self.plain = tkinter.font.Font(family=look.PLAIN, size=-self.scale(13))
        self.icon = tk.PhotoImage(file=look.ASSETS / "icon.png")
        root.iconphoto(True, self.icon)
        orb = min((56, 70, 84, 112), key=lambda size: abs(size - self.scale(56)))
        self.orb = tk.PhotoImage(file=look.ASSETS / f"orb{orb}.png")
        self.game = tk.StringVar()
        self.output = tk.StringVar(value=str(Path.home() / "Desktop" / install.FOLDER))
        self.state = "Choose your copy of Touhou 2 to begin."
        self.done = 0
        self.dark = look.load_dark()

        self.canvas = tk.Canvas(
            root, width=self.scale(WIDTH), height=self.scale(HEIGHT), highlightthickness=0
        )
        self.canvas.pack()
        self.make_widgets()
        self.paint()
        self.output.trace_add("write", lambda *_: self.paint_state())
        root.resizable(False, False)
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.deiconify()
        root.after(80, self.read_messages)

    def scale(self, size):
        return round(size * self.factor)

    def make_widgets(self):
        """In the order in which Tab goes through them."""
        def place(widget, x, y, width=None, height=None, inset=0):
            more = {}
            if width:
                more = {"width": self.scale(width - inset), "height": self.scale(height - 2)}
            self.canvas.create_window(
                self.scale(x) + (1 if inset else 0), self.scale(y) + (1 if inset else 0),
                window=widget, anchor="nw", **more,
            )
            return widget

        def button(text, command, x, y, width, primary=False, height=42):
            return place(look.Button(self, text, command, width, primary, height), x, y)

        def entry(variable, y, width):
            return place(
                tk.Entry(
                    self.root, textvariable=variable, relief="flat", font=self.plain,
                    highlightthickness=self.scale(1), borderwidth=self.scale(5),
                ), LEFT + 16, y, width, 40,
            )

        self.theme_button = button("", self.switch_theme, 614, 50, 120, height=38)
        self.fields = [entry(self.game, 188, 560)]
        browse_game = button("Browse", self.pick_game, 618, 187, 100, height=40)
        self.fields.append(entry(self.output, 304, 424))
        detect = button("Detect PSP", self.detect, 482, 303, 128, height=40)
        browse_output = button("Browse", self.pick_output, 618, 303, 100, height=40)
        self.log = place(
            tk.Text(
                self.root, relief="flat", wrap="word", font=self.plain, state="disabled",
                highlightthickness=self.scale(1), padx=self.scale(8), pady=self.scale(5),
            ), LEFT + 16, 500, 676, 104,
        )
        y = 640
        self.go = button("Convert & Prepare", self.start, LEFT, y, 178, primary=True)
        check = button("Check & Fix", self.check, 214, y, 122)
        update = button("Update PSP", self.update_psp, 346, y, 114)
        news = button("Check Updates", self.check_updates, 470, y, 136)
        folder = button("Open Folder", self.open_folder, 616, y, 118)
        self.locked = [browse_game, detect, browse_output, check, update, news]
        self.buttons = [self.theme_button, self.go, folder, *self.locked]

    def switch_theme(self):
        self.dark = not self.dark
        look.save_dark(self.dark)
        self.paint()

    def paint(self):
        self.colors = colors = look.DARK if self.dark else look.LIGHT
        canvas, scale = self.canvas, self.scale
        canvas.delete("art")

        def rectangle(x0, y0, x1, y1, fill, edge=None):
            canvas.create_rectangle(
                scale(x0), scale(y0), scale(x1) - (1 if edge else 0),
                scale(y1) - (1 if edge else 0), fill=fill,
                outline=edge or "", width=1 if edge else 0, tags="art",
            )

        def shade(x0, y0, x1, y1, kind):
            look.gradient(
                canvas, scale(x0), scale(y0), scale(x1), scale(y1), colors[kind], tags="art"
            )

        def text(x, y, words, color, size=1, anchor="w", tags="art"):
            return self.letters.draw(
                canvas, scale(x), scale(y), words, colors[color], size, anchor, tags
            )

        canvas["bg"] = colors["page"]
        for at in range(0, WIDTH, 8):
            rectangle(at, 134, at + 1, HEIGHT, colors["grid"])
        for at in range(136, HEIGHT, 8):
            rectangle(0, at, WIDTH, at + 1, colors["grid"])

        shade(0, 0, WIDTH, 28, "bar")
        link = text(22, 14, "415dotcom", "bar_text", tags=("art", "link"))
        text(WIDTH - 22, 14, f"v{install.VERSION}", "bar_text", anchor="e")
        x0, _, x1, y1 = canvas.bbox(link)
        canvas.create_line(
            x0, y1 - 1, x1, y1 - 1, fill=colors["bar"][0], tags=("art", "line")
        )
        canvas.tag_bind("link", "<Button-1>", lambda _: webbrowser.open(WEBSITE))
        for event, cursor, color in (
            ("<Enter>", "hand2", colors["bar_text"]), ("<Leave>", "", colors["bar"][0]),
        ):
            canvas.tag_bind("link", event, lambda _, cursor=cursor, color=color: (
                canvas.configure(cursor=cursor), canvas.itemconfigure("line", fill=color)
            ))

        shade(0, 28, WIDTH, 119, "header")
        canvas.create_image(scale(LEFT + 28), scale(73), image=self.orb, tags="art")
        text(LEFT + 72, 64, "Touhou 2 PSP Setup", "ink", 2)
        text(LEFT + 73, 94, "Story of Eastern Wonderland", "quiet")

        shade(0, 119, WIDTH, 134, "hinge")
        rectangle(0, 119, WIDTH, 120, colors["hinge_edge"])
        rectangle(0, 133, WIDTH, 134, colors["hinge_edge"])
        for x in (LEFT, RIGHT - 40):
            shade(x, 120, x + 40, 133, "joint")
            rectangle(x, 120, x + 1, 133, colors["joint_edge"])
            rectangle(x + 39, 120, x + 40, 133, colors["joint_edge"])

        for y0, y1, title in (
            (145, 238, "YOUR GAME"), (256, 382, "MEMORY STICK"), (400, 622, "PROGRESS"),
        ):
            rectangle(LEFT + 2, y0 + 2, RIGHT + 2, y1 + 2, colors["shadow"])
            rectangle(LEFT, y0, RIGHT, y1, colors["panel"], colors["panel_edge"])
            shade(LEFT + 1, y0 + 1, RIGHT - 1, y0 + 32, "strip")
            rectangle(LEFT + 1, y0 + 32, RIGHT - 1, y0 + 33, colors["strip_edge"])
            text(LEFT + 13, y0 + 16, title, "strip_text")
        text(RIGHT - 13, 161, ".hdi or .zip", "strip_text", anchor="e")
        canvas.create_text(
            scale(WIDTH / 2), scale(706), fill=colors["quiet"], font=self.plain, tags="art",
            text="No game files are included or uploaded. Unofficial fan port by 415.",
        )

        for field in self.fields:
            field.configure(
                bg=colors["field"], fg=colors["ink"], insertbackground=colors["ink"],
                disabledbackground=colors["off"], disabledforeground=colors["quiet"],
                highlightbackground=colors["field_edge"], highlightcolor=colors["blue"],
                selectbackground=colors["blue"], selectforeground=colors["field"],
            )
        self.log.configure(
            bg=colors["field"], fg=colors["ink"], highlightbackground=colors["field_edge"],
            highlightcolor=colors["blue"], selectbackground=colors["blue"],
            selectforeground=colors["field"],
        )
        self.theme_button.text = "Light mode" if self.dark else "Dark mode"
        for button in self.buttons:
            button.paint()
        self.paint_state()
        if sys.platform == "win32":
            import ctypes
            self.root.update_idletasks()
            dark_title_bar = 20
            ctypes.windll.dwmapi.DwmSetWindowAttribute(
                ctypes.windll.user32.GetParent(self.root.winfo_id()), dark_title_bar,
                ctypes.byref(ctypes.c_int(self.dark)), 4,
            )

    def paint_state(self):
        """Only what changes during the work."""
        colors, canvas, scale = self.colors, self.canvas, self.scale
        canvas.delete("state")

        def text(x, y, words, color):
            canvas.create_text(
                scale(x), scale(y), text=look.shorten(words, self.plain, scale(676)),
                fill=colors[color], font=self.plain, anchor="w", tags=("art", "state"),
            )

        if self.output.get().strip():
            note = f"The game goes to {self.folder()}"
        else:
            note = "Choose where the game should go."
        text(LEFT + 16, 361, note, "quiet")
        self.letters.draw(
            canvas, scale(RIGHT - 13), scale(416), f"{round(self.done * 100)}%",
            colors["strip_text"], anchor="e", tags=("art", "state"),
        )
        x0, x1, y0, y1 = scale(LEFT + 16), scale(RIGHT - 16), scale(448), scale(464)
        canvas.create_rectangle(
            x0, y0, x1 - 1, y1 - 1, fill=colors["track"], outline=colors["field_edge"],
            tags=("art", "state"),
        )
        end = x0 + 2 + round((x1 - x0 - 4) * self.done)
        if self.done:
            look.gradient(
                canvas, x0 + 2, y0 + 2, end, y1 - 2, colors["fill"], tags=("art", "state")
            )
        text(LEFT + 16, 482, self.state, "ink")

    def say(self, text):
        self.state = text
        self.paint_state()

    # Everything below the next two functions runs in a second thread, so that
    # the window stays alive. Only messages come back.

    def run(self, work):
        """[work] returns the sentence to end with."""
        if self.busy:
            return
        self.busy = True
        self.cancel.clear()
        self.done = 0
        self.lock(True)

        def worker():
            try:
                self.messages.put(("done", work()))
            except Cancelled:
                self.messages.put(("done", "Cancelled. Nothing was changed."))
            except (ConvertError, OSError) as error:
                self.messages.put(("error", str(error)))
            except Exception:
                self.messages.put(("error", traceback.format_exc(limit=-2)))

        threading.Thread(target=worker, daemon=True).start()

    def lock(self, locked):
        for field in self.fields:
            field["state"] = "disabled" if locked else "normal"
        for button in self.locked:
            button.set(enabled=not locked)

    def read_messages(self):
        while not self.messages.empty():
            kind, value = self.messages.get()
            if kind == "progress":
                self.done, text = value
                if text != self.state:
                    self.write(text)
                self.say(text)
                continue
            if kind == "log":
                self.write(value)
                continue
            if kind == "chime":
                look.play_chime()
                continue
            if kind == "newer":
                self.newer = value
                continue
            if kind == "restart":
                install.start_again(Path(sys.executable))
                self.root.destroy()
                return
            self.busy = False
            self.lock(False)
            self.go.set("Convert & Prepare", True)
            self.say(value if kind == "done" else "That did not work.")
            self.write(value)
            if kind == "error":
                messagebox.showerror("Touhou 2 PSP Setup", value)
            if self.newer:
                release, self.newer = self.newer, None
                self.offer(release)
        self.root.after(80, self.read_messages)

    def write(self, text):
        self.log["state"] = "normal"
        self.log.insert("end", text + "\n")
        self.log.see("end")
        self.log["state"] = "disabled"

    def report(self, fraction, text):
        if self.cancel.is_set():
            raise Cancelled
        self.messages.put(("progress", (fraction, text)))

    def folder(self):
        return install.target_folder(self.output.get().strip())

    def pick_game(self):
        name = filedialog.askopenfilename(
            title="Your copy of Touhou 2",
            filetypes=[("PC-98 hard disk image", "*.hdi *.zip"), ("All files", "*.*")],
        )
        if name:
            self.game.set(str(Path(name)))

    def pick_output(self):
        name = filedialog.askdirectory(title="Memory stick or folder")
        if name:
            self.output.set(str(Path(name)))

    def detect(self):
        place = install.find_psp()
        if place:
            self.output.set(str(install.target_folder(place)))
            self.say(f"Found a PSP memory stick at {place}")
        else:
            messagebox.showinfo(
                "Detect PSP",
                "No PSP memory stick was found.\n\nConnect the PSP and choose Settings, "
                "USB Connection on it, or put its memory stick into a card reader. "
                "Then press Detect PSP again.",
            )

    def start(self):
        if self.busy:
            self.cancel.set()
            self.go.set("Cancelling...", False)
            return
        if not self.game.get().strip():
            messagebox.showinfo(
                "Touhou 2 PSP Setup", "Choose your copy of the game first (field 1)."
            )
            return
        if not self.output.get().strip():
            messagebox.showinfo(
                "Touhou 2 PSP Setup", "Choose the memory stick or a folder first (field 2)."
            )
            return
        source, folder = Path(self.game.get().strip()), self.folder()
        self.go.set("Cancel")

        def work():
            self.convert(source, folder, report=self.report)
            program = install.own_program()
            if program is None:
                return (
                    f"{install.DATA_FILE} is ready. {install.PROGRAM_FILE} was not found "
                    "beside this tool: press Update PSP to download it."
                )
            if program.resolve() != (folder / install.PROGRAM_FILE).resolve():
                install.write_file(folder / install.PROGRAM_FILE, program.read_bytes())
            self.messages.put(("progress", (1.0, "Copied the PSP program.")))
            self.messages.put(("chime", None))
            if folder.parent.name.upper() == "GAME":
                return "Done. Eject the memory stick, then start the game from the Game menu."
            return f"Done. Copy the {folder.name} folder to PSP/GAME on the memory stick."

        self.run(work)

    def check(self):
        folder = self.folder()

        def work():
            self.messages.put(("log", f"Checking {folder}"))
            results = install.check_and_fix(folder, install.own_program())
            for good, text in results:
                self.messages.put(("log", ("OK: " if good else "Problem: ") + text))
            if all(good for good, _ in results):
                return "Everything is in place."
            return "Something is missing. The list above says what to do."

        self.run(work)

    def update_psp(self):
        folder = self.folder()

        def work():
            self.report(0, "Looking for the newest version")
            release = install.latest_release()
            text = f"Downloading {install.PROGRAM_FILE} {release['tag_name']}"
            data = install.download_program(
                release, lambda done: self.report(done * 0.9, text)
            )
            install.write_file(folder / install.PROGRAM_FILE, data)
            self.messages.put(("progress", (1.0, f"Wrote {folder / install.PROGRAM_FILE}")))
            problem = install.data_problem(folder / install.DATA_FILE)
            if problem:
                return f"Updated. {problem} Press Convert & Prepare to make it."
            return f"Updated to {release['tag_name']}. Scores and settings were kept."

        self.run(work)

    def check_updates(self):
        def work():
            release = install.latest_release()
            tag = release["tag_name"]
            if install.version_number(tag) <= install.version_number(install.VERSION):
                return "This is the newest version."
            self.messages.put(("newer", release))
            return f"Version {tag.lstrip('v')} is out."

        self.run(work)

    def offer(self, release):
        version = release["tag_name"].lstrip("v")
        if not install.can_update_itself():
            webbrowser.open(f"https://github.com/{install.REPOSITORY}/releases/latest")
        elif messagebox.askyesno(
            "Touhou 2 PSP Setup",
            f"Version {version} is out. You have {install.VERSION}.\n\n"
            "Download it now? This program then starts again by itself.",
        ):
            self.update_itself(release, version)

    def update_itself(self, release, version):
        def work():
            text = f"Downloading version {version}"
            self.report(0, text)
            package = install.download(
                release, install.PACKAGE_FILE, lambda done: self.report(done * 0.95, text)
            )
            programs = install.read_package(package)
            self.report(0.95, "Replacing this program")
            install.replace_itself(Path(sys.executable), *programs)
            self.messages.put(("restart", None))
            return f"Version {version} is ready. Starting it."

        self.run(work)
        self.go.set("Cancel")

    def open_folder(self):
        folder = self.folder()
        while not install.is_folder(folder) and folder != folder.parent:
            folder = folder.parent
        if sys.platform == "win32":
            os.startfile(folder)
        else:
            subprocess.Popen(["open" if sys.platform == "darwin" else "xdg-open", folder])

    def close(self):
        if self.busy and not messagebox.askokcancel(
            "Touhou 2 PSP Setup", "Work is still going on. Stop it and close?"
        ):
            return
        self.cancel.set()
        self.root.destroy()


def open_window(convert):
    if sys.platform == "win32":
        import ctypes
        ctypes.windll.shcore.SetProcessDpiAwareness(1)
    if install.can_update_itself():
        threading.Thread(
            target=install.remove_old, args=[Path(sys.executable)], daemon=True
        ).start()
    Window(convert).root.mainloop()
