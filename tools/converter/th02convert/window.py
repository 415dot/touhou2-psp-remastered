"""The converter as a window, for everyone who does not like command lines."""

import os
import queue
import subprocess
import sys
import threading
import tkinter as tk
import traceback
import webbrowser
from pathlib import Path
from tkinter import filedialog, messagebox, ttk

from . import ConvertError, install

PAGE = "#EFE8F7"
CARD = "#FFFFFF"
HEADER = "#3A1560"
TEXT = "#2B1745"
QUIET = "#6A5886"
LINE = "#CDBBE3"
FIELD = "#FAF7FE"
PLAIN = "#E6DAF3"
PURPLE = "#7A35B8"
RED = "#B3264A"
GREEN = "#1F7A5A"
YELLOW = "#FFE45C"
FONT = "Segoe UI" if sys.platform == "win32" else "TkDefaultFont"


class Cancelled(Exception):
    pass


class Window:
    def __init__(self, convert):
        self.convert = convert
        self.messages = queue.Queue()
        self.cancel = threading.Event()
        self.busy = False
        self.root = root = tk.Tk()
        root.title("Touhou 2 PSP Setup")
        root.configure(bg=PAGE)
        self.icon = tk.PhotoImage(file=Path(__file__).with_name("icon.png"))
        root.iconphoto(True, self.icon)
        self.game = tk.StringVar()
        self.output = tk.StringVar(value=str(Path.home() / "Desktop" / install.FOLDER))
        self.state = tk.StringVar(value="Choose your copy of Touhou 2 to begin.")
        self.output_note = tk.StringVar()
        self.build_header()
        self.build_card()
        self.label(
            root, "No game files are included or uploaded. Unofficial fan port by 415.",
            9, QUIET,
        ).pack(pady=(0, 12))
        self.output.trace_add("write", lambda *_: self.show_output())
        self.show_output()
        root.update_idletasks()
        root.minsize(root.winfo_reqwidth(), root.winfo_reqheight())
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.after(80, self.read_messages)

    def label(self, parent, text, size=10, color=TEXT, bold=False, **more):
        return tk.Label(
            parent, text=text, bg=parent["bg"], fg=color, anchor="w",
            font=(FONT, size, "bold" if bold else "normal"), **more,
        )

    def button(self, parent, text, command, color=PLAIN):
        ink = TEXT if color == PLAIN else "#FFFFFF"
        return tk.Button(
            parent, text=text, command=command, bg=color, fg=ink,
            activebackground=TEXT, activeforeground="#FFFFFF",
            disabledforeground="#8C7DA3" if color == PLAIN else "#D9CFE6", relief="flat", borderwidth=0,
            padx=14, pady=7, cursor="hand2", highlightthickness=2,
            highlightbackground=parent["bg"], highlightcolor=TEXT,
            font=(FONT, 10, "normal" if color == PLAIN else "bold"),
        )

    def build_header(self):
        header = tk.Frame(self.root, bg=HEADER)
        header.pack(fill="x")
        self.small_icon = self.icon.subsample(2)
        tk.Label(header, image=self.small_icon, bg=HEADER).pack(
            side="left", padx=(24, 14), pady=12
        )
        titles = tk.Frame(header, bg=HEADER)
        titles.pack(side="left")
        self.label(
            titles, f"Touhou 2 PSP Setup  v{install.VERSION}", 16, YELLOW, True
        ).pack(anchor="w")
        self.label(
            titles, "Prepares your own copy of Story of Eastern Wonderland for the PSP",
            10, "#E9DDF7",
        ).pack(anchor="w")
        self.update_button = self.button(header, "Check Updates", self.check_updates)
        self.update_button.pack(side="right", padx=24)

    def field(self, card, title, variable, buttons):
        self.label(card, title, 10, bold=True).pack(fill="x", padx=20, pady=(16, 5))
        row = tk.Frame(card, bg=CARD)
        row.pack(fill="x", padx=20)
        entry = tk.Entry(
            row, textvariable=variable, bg=FIELD, fg=TEXT, relief="flat", width=62,
            font=(FONT, 10), highlightthickness=1, highlightbackground=LINE,
            highlightcolor=PURPLE,
        )
        entry.pack(side="left", fill="x", expand=True, ipady=6)
        made = [entry]
        for text, command, color in buttons:
            made.append(self.button(row, text, command, color))
            made[-1].pack(side="left", padx=(8, 0))
        return made

    def build_card(self):
        card = tk.Frame(self.root, bg=CARD, highlightthickness=1, highlightbackground=LINE)
        card.pack(fill="both", expand=True, padx=20, pady=16)
        self.locked = self.field(
            card, "1. Your copy of the game (the .hdi file, or the .zip it came in)",
            self.game, [("Browse...", self.pick_game, PLAIN)],
        )
        self.locked += self.field(
            card, "2. Memory stick or folder", self.output,
            [("Detect PSP", self.detect, GREEN), ("Browse...", self.pick_output, PLAIN)],
        )
        tk.Label(
            card, textvariable=self.output_note, bg=CARD, fg=QUIET, anchor="w",
            font=(FONT, 9),
        ).pack(fill="x", padx=20, pady=(5, 0))

        style = ttk.Style()
        style.theme_use("clam")
        style.configure(
            "TH.Horizontal.TProgressbar", background=PURPLE, troughcolor=PLAIN,
            bordercolor=PLAIN, lightcolor=PURPLE, darkcolor=PURPLE,
        )
        self.bar = ttk.Progressbar(card, style="TH.Horizontal.TProgressbar", maximum=1)
        self.bar.pack(fill="x", padx=20, pady=(20, 5))
        tk.Label(
            card, textvariable=self.state, bg=CARD, fg=TEXT, anchor="w", font=(FONT, 10),
        ).pack(fill="x", padx=20)
        self.log = tk.Text(
            card, height=7, width=80, bg=FIELD, fg=TEXT, relief="flat", wrap="word",
            font=(FONT, 9), highlightthickness=1, highlightbackground=LINE,
            padx=8, pady=6, state="disabled",
        )
        self.log.pack(fill="both", expand=True, padx=20, pady=(8, 14))

        row = tk.Frame(card, bg=CARD)
        row.pack(fill="x", padx=20, pady=(0, 18))
        self.go = self.button(row, "Convert & Prepare", self.start, PURPLE)
        self.go.pack(side="left")
        check = self.button(row, "Check & Fix", self.check)
        check.pack(side="left", padx=8)
        update = self.button(row, "Update PSP", self.update_psp)
        update.pack(side="left")
        self.button(row, "Open Folder", self.open_folder).pack(side="right")
        self.locked += [check, update, self.update_button]

    # Everything below the next two functions runs in a second thread, so that
    # the window stays alive. Only messages come back.

    def run(self, work):
        """[work] returns the sentence to end with."""
        if self.busy:
            return
        self.busy = True
        self.cancel.clear()
        self.bar["value"] = 0
        for widget in self.locked:
            widget["state"] = "disabled"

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

    def read_messages(self):
        while not self.messages.empty():
            kind, value = self.messages.get()
            if kind == "progress":
                self.bar["value"], text = value
                if text != self.state.get():
                    self.state.set(text)
                    self.write(text)
                continue
            if kind == "log":
                self.write(value)
                continue
            if kind == "open":
                webbrowser.open(value)
                continue
            self.busy = False
            for widget in self.locked:
                widget["state"] = "normal"
            self.go.configure(text="Convert & Prepare", state="normal")
            self.state.set(value if kind == "done" else "That did not work.")
            self.write(value)
            if kind == "error":
                messagebox.showerror("Touhou 2 PSP Setup", value)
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

    def show_output(self):
        if self.output.get().strip():
            self.output_note.set(f"The game goes to {self.folder()}")
        else:
            self.output_note.set("Choose where the game should go.")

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
            self.state.set(f"Found a PSP memory stick at {place}")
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
            self.go.configure(text="Cancelling...", state="disabled")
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
        self.go["text"] = "Cancel"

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
            self.messages.put(
                ("open", f"https://github.com/{install.REPOSITORY}/releases/latest")
            )
            return f"{tag} is out. Its page opens in your browser."

        self.run(work)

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
    Window(convert).root.mainloop()
