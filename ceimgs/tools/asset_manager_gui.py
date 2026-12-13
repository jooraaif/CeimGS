#!/usr/bin/env python3
# CeimGS - Asset Manager application
#
# Tkinter interface for resource management and launching CeimGS.
# See LEGAL.md for copyright and licensing information.

"""CeimGS Asset Manager — standalone Tkinter Windows application.

Launch during development: python ceimgs/tools/asset_manager_gui.py
Windows standalone build: run ceimgs/tools/build_asset_manager.ps1

The GUI never supplies include_highscores=True. Its disk operations are
implemented by the existing M5.01 ProDOS extractor (asset_manager_core.py).
"""

from __future__ import annotations

import os
from pathlib import Path
import queue
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, scrolledtext, ttk
from typing import Optional, Tuple

from asset_manager_core import Result, run_operation

APP_TITLE = "CeimGS Asset Manager"
GAME_EXE = "CeimGS.exe"
DISK_FILETYPES = [
    ("Apple IIgs disk images", "*.2mg *.2img *.po"),
    ("2IMG disks", "*.2mg *.2img"),
    ("ProDOS-order disks", "*.po"),
    ("All files", "*.*"),
]


def suggested_destination() -> str:
    """Do not guess a writable installation if CeimGS.exe is absent."""
    possible = Path(sys.executable).parent if getattr(sys, "frozen", False) else Path.cwd()
    if (possible / GAME_EXE).is_file():
        return str(possible)
    return ""


class AssetManager:
    def __init__(self, root: tk.Tk):
        self.root = root
        self.root.title(APP_TITLE)
        self.root.minsize(720, 580)
        self.root.geometry("830x680")
        self.root.protocol("WM_DELETE_WINDOW", self._on_close)

        if sys.platform == "win32":
            try:
                if getattr(sys, "frozen", False):
                    icon = next((Path(sys._MEIPASS) / "branding").glob("*.ico"), None)
                else:
                    icon = Path(__file__).resolve().parents[2] / "CeimGS.ico"
                if icon is not None and icon.is_file():
                    root.iconbitmap(str(icon))
                root.tk.call("tk", "scaling", 1.15)
                ttk.Style(root).theme_use("vista")
            except tk.TclError:
                pass
        self.disk_a = tk.StringVar()
        self.disk_b = tk.StringVar()
        self.destination = tk.StringVar(value=suggested_destination())
        self.allow_replace = tk.BooleanVar(value=False)
        self.status = tk.StringVar(value="Choose Disk A, Disk B and your CeimGS game folder.")
        self.busy = False
        self.last_result: Optional[Result] = None
        self.pending: "queue.Queue[Tuple[str, object]]" = queue.Queue()
        self._controls = []

        container = ttk.Frame(root, padding=18)
        container.pack(fill="both", expand=True)
        container.columnconfigure(0, weight=1)
        container.rowconfigure(5, weight=1)

        ttk.Label(container, text="CeimGS Asset Manager",
                  font=("Segoe UI", 18, "bold")).grid(row=0, column=0, sticky="w")
        ttk.Label(container,
                  text="Prepare exact original Apple IIgs resources for CeimGS — no Python installation needed in the packaged app.",
                  wraplength=770).grid(row=1, column=0, sticky="w", pady=(2, 14))

        form = ttk.LabelFrame(container, text="Original game disks and destination", padding=12)
        form.grid(row=2, column=0, sticky="ew")
        form.columnconfigure(1, weight=1)
        self._path_row(form, 0, "Disk A", self.disk_a, self._choose_a)
        self._path_row(form, 1, "Disk B", self.disk_b, self._choose_b)
        self._path_row(form, 2, "Game folder", self.destination, self._choose_folder)

        note = ttk.Frame(container)
        note.grid(row=3, column=0, sticky="ew", pady=(12, 4))
        ttk.Label(note, text="Game folder contains CeimGS.exe, RASTAN/ and MAPS/ (or choose a separate Original/ folder).",
                  wraplength=770).pack(anchor="w")
        ttk.Label(note, text="HIGHSCORES, existing Finder files, icons, and *.decoded research files are always preserved.",
                  wraplength=770).pack(anchor="w", pady=(3, 0))

        toolbar = ttk.Frame(container)
        toolbar.grid(row=4, column=0, sticky="ew", pady=(9, 9))
        self.inspect_button = ttk.Button(toolbar, text="1. Inspect disks", command=lambda: self._start("inspect"))
        self.inspect_button.pack(side="left", padx=(0, 7))
        self.extract_button = ttk.Button(toolbar, text="2. Extract resources", command=lambda: self._start("extract"))
        self.extract_button.pack(side="left", padx=(0, 7))
        self.verify_button = ttk.Button(toolbar, text="3. Verify files", command=lambda: self._start("verify"))
        self.verify_button.pack(side="left", padx=(0, 7))
        self.launch_button = ttk.Button(toolbar, text="Launch CeimGS", command=self._launch_game)
        self.launch_button.pack(side="right")
        self._controls += [self.inspect_button, self.extract_button, self.verify_button, self.launch_button]

        logframe = ttk.LabelFrame(container, text="Resource report", padding=8)
        logframe.grid(row=5, column=0, sticky="nsew")
        logframe.columnconfigure(0, weight=1)
        logframe.rowconfigure(0, weight=1)
        self.log = scrolledtext.ScrolledText(logframe, height=13, wrap="none", state="disabled",
                                             font=("Consolas", 9))
        self.log.grid(row=0, column=0, sticky="nsew")

        bottom = ttk.Frame(container)
        bottom.grid(row=6, column=0, sticky="ew", pady=(11, 0))
        self.replace_check = ttk.Checkbutton(
            bottom, text="Allow replacing differing game resources (not HIGHSCORES)",
            variable=self.allow_replace)
        self.replace_check.pack(anchor="w")
        self._controls.append(self.replace_check)
        self.progress = ttk.Progressbar(bottom, mode="indeterminate")
        self.progress.pack(fill="x", pady=(9, 7))
        ttk.Label(bottom, textvariable=self.status, wraplength=770).pack(anchor="w")

        for field in (self.disk_a, self.disk_b, self.destination):
            field.trace_add("write", self._invalidate)
        self._append("Select your two original Rastan game images (.2mg or .po), then Inspect.\n"
                     "Extraction retains packed/raw bytes as required by CeimGS.\n")
        self._refresh_launch()

    def _path_row(self, parent, row: int, title: str, variable: tk.StringVar, browse) -> None:
        ttk.Label(parent, text=title, width=13).grid(row=row, column=0, sticky="w", pady=5)
        entry = ttk.Entry(parent, textvariable=variable)
        entry.grid(row=row, column=1, sticky="ew", padx=(4, 8), pady=5)
        button = ttk.Button(parent, text="Browse...", command=browse)
        button.grid(row=row, column=2, sticky="e", pady=5)
        self._controls.extend([entry, button])

    def _choose_a(self) -> None:
        value = filedialog.askopenfilename(parent=self.root, title="Select original Rastan disk A",
                                           filetypes=DISK_FILETYPES)
        if value:
            self.disk_a.set(value)

    def _choose_b(self) -> None:
        value = filedialog.askopenfilename(parent=self.root, title="Select original Rastan disk B",
                                           filetypes=DISK_FILETYPES)
        if value:
            self.disk_b.set(value)

    def _choose_folder(self) -> None:
        value = filedialog.askdirectory(parent=self.root, title="Select CeimGS game resource folder",
                                         mustexist=True)
        if value:
            self.destination.set(value)

    def _invalidate(self, *_unused) -> None:
        self.last_result = None
        self._refresh_launch()

    def _refresh_launch(self) -> None:
        folder = self.destination.get().strip()
        exe = Path(folder) / GAME_EXE if folder else None
        self.launch_button.configure(state="normal" if not self.busy and exe and exe.is_file() else "disabled")

    def _append(self, message: str) -> None:
        self.log.configure(state="normal")
        self.log.insert("end", message.rstrip() + "\n")
        self.log.see("end")
        self.log.configure(state="disabled")

    def _set_busy(self, busy: bool) -> None:
        self.busy = busy
        for control in self._controls:
            control.configure(state="disabled" if busy else "normal")
        if busy:
            self.progress.start(12)
        else:
            self.progress.stop()
        self._refresh_launch()

    def _start(self, operation: str) -> None:
        if self.busy:
            return
        a, b = self.disk_a.get().strip(), self.disk_b.get().strip()
        dest = self.destination.get().strip()
        if not a or not b:
            messagebox.showwarning(APP_TITLE, "Choose both game disk images.", parent=self.root)
            return
        if operation != "inspect" and not dest:
            messagebox.showwarning(APP_TITLE, "Choose your CeimGS game resource folder.", parent=self.root)
            return
        overwrite = operation == "extract" and self.allow_replace.get()
        if overwrite and not messagebox.askyesno(APP_TITLE,
                "Replace differing original game resource files in the selected folder?\n\n"
                "This cannot be undone. Your HIGHSCORES file and unrelated files are always excluded.",
                icon="warning", parent=self.root):
            return
        if operation == "extract" and not messagebox.askokcancel(APP_TITLE,
                f"Extract original game resources into:\n\n{dest}\n\n"
                "Identical files will be left unchanged. Differing files require explicit overwrite permission. "
                "Saved HIGHSCORES are always preserved.", parent=self.root):
            return
        self._set_busy(True)
        self.status.set(f"{operation.capitalize()} in progress...")
        self._append(f"\n--- {operation.upper()} ---")
        t = threading.Thread(target=self._worker, args=(a, b, dest, operation, overwrite),
                             daemon=True)
        t.start()
        self.root.after(70, self._poll)

    def _worker(self, a: str, b: str, dest: str, operation: str, overwrite: bool) -> None:
        try:
            outcome = run_operation(a, b, dest, operation, overwrite=overwrite)
            self.pending.put(("result", outcome))
        except Exception as exc:
            self.pending.put(("error", exc))

    def _poll(self) -> None:
        try:
            kind, payload = self.pending.get_nowait()
        except queue.Empty:
            if self.busy:
                self.root.after(70, self._poll)
            return
        self._set_busy(False)
        if kind == "error":
            self.status.set("Operation failed; no success has been claimed.")
            self._append(f"ERROR: {payload}")
            messagebox.showerror(APP_TITLE, str(payload), parent=self.root)
            return
        assert isinstance(payload, Result)
        self.last_result = payload
        self._append(payload.log)
        self.status.set(payload.summary)
        self._append(payload.summary)
        # Avoid interrupting inspection with a modal dialog; show confirmation
        # for the two operations where success matters to installation safety.
        if payload.operation != "inspect":
            messagebox.showinfo(APP_TITLE, payload.summary, parent=self.root)

    def _launch_game(self) -> None:
        dest = Path(self.destination.get().strip())
        exe = dest / GAME_EXE
        if not exe.is_file():
            messagebox.showwarning(APP_TITLE, "CeimGS.exe not found in the selected folder.", parent=self.root)
            return
        try:
            # Explicit root and CWD avoid shortcut/IDE working-directory issues.
            subprocess.Popen([str(exe), str(dest)], cwd=str(dest), close_fds=True)
        except OSError as exc:
            messagebox.showerror(APP_TITLE, f"Unable to launch CeimGS:\n{exc}", parent=self.root)

    def _on_close(self) -> None:
        if self.busy:
            messagebox.showinfo(APP_TITLE, "Finish the current operation before closing.", parent=self.root)
            return
        self.root.destroy()


def main() -> None:
    root = tk.Tk()
    AssetManager(root)
    root.mainloop()


if __name__ == "__main__":
    main()