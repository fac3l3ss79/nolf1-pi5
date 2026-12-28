#!/usr/bin/env python3
"""Native Linux desktop launcher for the existing Raspberry Pi 5 host."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
RUNNER = ROOT / "run-rpi5.sh"

DEFAULTS = {
    "game_dir": "",
    "renderer": "GLES",
    "fullscreen": True,
    "screen": "640x480",
    "gpu_scale": "0.75",
    "max_height": "1080",
    "reflection_max": "1024",
    "cpu_skin": True,
    "vsync": False,
    "aniso": "1",
    "msaa": "1",
    "trilinear": False,
}
CHOICES = {
    "renderer": ("GLES", "Software"),
    "screen": ("640x480", "800x600", "1024x768", "1280x720", "1280x800", "1366x768", "1920x1080"),
    "gpu_scale": ("0.5", "0.625", "0.75", "0.875", "1.0"),
    "max_height": ("480", "720", "900", "1080", "0"),
    "reflection_max": ("256", "512", "768", "1024", "0"),
    "aniso": ("1", "2", "4", "8", "16"),
    "msaa": ("1", "2", "4", "8"),
}

def xdg_dir(variable, fallback):
    return Path(os.environ.get(variable) or Path.home() / fallback).expanduser() / "nolf1"

def settings_path():
    return xdg_dir("XDG_CONFIG_HOME", ".config") / "rpi5-launcher.json"

def log_path():
    return xdg_dir("XDG_STATE_HOME", ".local/state") / "rpi5-launcher.log"

def has_stage7():
    # Optional: files may be installed independently; this is a source marker,
    # not proof that the executable has been rebuilt with the optional stage.
    return (ROOT / "README-rpi5-stage7.md").is_file()

def normalise(data):
    if not isinstance(data, dict):
        raise ValueError("Settings must be a JSON object")
    result = DEFAULTS.copy()
    for key, default in DEFAULTS.items():
        if key not in data:
            continue
        value = data[key]
        if type(value) is not type(default) or (key in CHOICES and value not in CHOICES[key]):
            raise ValueError(f"Invalid setting: {key}")
        result[key] = value
    return result

def load_settings(path):
    if not path.exists():
        return DEFAULTS.copy()
    return normalise(json.loads(path.read_text(encoding="utf-8")))

def save_settings(path, settings):
    settings = normalise(settings)
    path.parent.mkdir(parents=True, exist_ok=True)
    # Atomic replacement; an interrupted write leaves the previous settings.
    fd, temp = tempfile.mkstemp(prefix=".rpi5-launcher-", dir=path.parent)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as file:
            json.dump(settings, file, indent=2)
            file.write("\n")
        os.replace(temp, path)
    finally:
        if os.path.exists(temp):
            os.unlink(temp)

def launch_spec(settings, optional_stage7=False):
    s = normalise(settings)
    if not s["game_dir"].strip():
        raise ValueError("Select the installed game directory")
    folder = Path(s["game_dir"]).expanduser().resolve()
    if not folder.is_dir():
        raise ValueError(f"Game directory not found: {folder}")
    if ":" in str(folder):
        raise ValueError("Game directory must not contain a colon")
    # Keep the existing runner responsible for finding data and using a
    # private writable profile. Never invoke a constructed shell command.
    args = [str(RUNNER), str(folder)]
    on = lambda value: "1" if value else "0"
    env = {
        "LT_GLES": on(s["renderer"] == "GLES"),
        "LT_FULLSCREEN": on(s["fullscreen"]),
        "LT_SCREEN": s["screen"],
        "LT_GPU_SCALE": s["gpu_scale"],
        "LT_GPU_MAX_HEIGHT": s["max_height"],
        "LT_GPU_REFLECTION_MAX": s["reflection_max"],
        "LT_GLES_VSYNC": on(s["vsync"]),
        "LT_GPUSKIN": on(not s["cpu_skin"]),
        "LT_GLES_CPU_SKIN": on(s["cpu_skin"]),
        # Also understood by the optional Stage 2, harmless without it.
        "LT_GLES_SKIN": "cpu" if s["cpu_skin"] else "auto",
    }
    # LT_SOFTWARE is a presence flag, so "0" does not disable it.
    remove = ["LT_SOFTWARE"]
    if s["renderer"] == "Software":
        env["LT_SOFTWARE"] = "1"
        remove = []
    if optional_stage7:
        env.update(LT_ANISO=s["aniso"], LT_MSAA=s["msaa"],
                   LT_NOTRILINEAR=on(not s["trilinear"]))
    return args, env, remove

def child_environment(updates, remove, inherited=None):
    env = dict(os.environ if inherited is None else inherited)
    for name in remove:
        env.pop(name, None)
    env.update(updates)
    return env

def shell_preview(args, env, remove):
    return shlex.join(["env"] + [item for name in remove for item in ("-u", name)]
                      + [f"{k}={v}" for k, v in env.items()] + args)

def graphical(settings, warning=None):
    try:
        import tkinter as tk
        from tkinter import ttk, filedialog, messagebox
    except ImportError:
        raise SystemExit("Install python3-tk, or use ./launch-rpi5.py --run GAME_DIR")
    try:
        root = tk.Tk()
    except tk.TclError as exc:
        raise SystemExit(f"Desktop display not available: {exc}; use --run or --print-command")
    root.title("NOLF — Raspberry Pi 5")
    root.minsize(620, 0)
    main = ttk.Frame(root, padding=16)
    main.grid(sticky="nsew")
    root.columnconfigure(0, weight=1)
    main.columnconfigure(1, weight=1)
    variables = {key: (tk.BooleanVar(value=value) if isinstance(value, bool)
                       else tk.StringVar(value=value))
                 for key, value in settings.items()}
    row = 0

    def choice(text, key):
        nonlocal row
        ttk.Label(main, text=text).grid(row=row, column=0, sticky="w", pady=4)
        cb = ttk.Combobox(main, textvariable=variables[key], values=CHOICES[key], state="readonly")
        cb.grid(row=row, column=1, columnspan=2, sticky="ew", padx=(12, 0), pady=4)
        row += 1
        return cb

    def check(text, key):
        nonlocal row
        ttk.Checkbutton(main, text=text, variable=variables[key]).grid(
            row=row, column=0, columnspan=3, sticky="w", pady=4)
        row += 1

    def browse():
        value = filedialog.askdirectory(initialdir=variables["game_dir"].get() or str(Path.home()))
        if value:
            variables["game_dir"].set(value)

    ttk.Label(main, text="Game data folder").grid(row=row, column=0, sticky="w", pady=4)
    ttk.Entry(main, textvariable=variables["game_dir"], width=36).grid(
        row=row, column=1, sticky="ew", padx=12)
    ttk.Button(main, text="Browse…", command=browse).grid(row=row, column=2, sticky="e")
    row += 1
    choice("Renderer", "renderer")
    choice("Interface resolution", "screen")
    choice("3D resolution scale", "gpu_scale")
    choice("3D height cap (0 = none)", "max_height")
    choice("Reflection size cap (0 = none)", "reflection_max")
    check("Fullscreen desktop", "fullscreen")
    check("CPU skinning (recommended for Pi 5)", "cpu_skin")
    check("Vertical synchronization", "vsync")
    stage7 = has_stage7()
    if stage7:
        ttk.Separator(main).grid(row=row, column=0, columnspan=3, sticky="ew", pady=8)
        row += 1
        ttk.Label(main, text="Optional Stage 7 — requires rebuilt executable").grid(
            row=row, column=0, columnspan=3, sticky="w")
        row += 1
        choice("Anisotropic filtering", "aniso")
        choice("MSAA samples (1 = off)", "msaa")
        check("Trilinear texture filtering", "trilinear")

    status = tk.StringVar(value=warning or "")
    ttk.Label(main, textvariable=status, wraplength=570).grid(
        row=row, column=0, columnspan=3, sticky="w", pady=(10, 4))
    row += 1
    child = None

    def current():
        return normalise({key: value.get() for key, value in variables.items()})

    def save():
        try:
            save_settings(settings_path(), current())
            status.set("Settings saved.")
            return True
        except (OSError, ValueError) as exc:
            messagebox.showerror("Could not save settings", str(exc))
            return False

    def defaults():
        # Keep the selected data folder when restoring graphics defaults.
        for key, value in DEFAULTS.items():
            if key != "game_dir":
                variables[key].set(value)
        status.set("Recommended settings restored.")

    def poll():
        nonlocal child
        code = child.poll()
        if code is None:
            root.after(500, poll)
            return
        child = None
        play.state(["!disabled"])
        status.set(f"Game exited ({code}). Log: {log_path()}")
        root.deiconify()

    def start():
        nonlocal child
        if child is not None:
            return
        try:
            args, updates, remove = launch_spec(current(), stage7)
            if not os.access(RUNNER, os.X_OK):
                raise OSError(f"Launcher not executable: {RUNNER}")
            if not save():
                return
            path = log_path()
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("w", encoding="utf-8") as file:
                child = subprocess.Popen(args, env=child_environment(updates, remove),
                                         cwd=ROOT, stdout=file, stderr=subprocess.STDOUT)
            play.state(["disabled"])
            status.set(f"Game running. Log: {path}")
            root.iconify()
            root.after(500, poll)
        except (ValueError, OSError) as exc:
            messagebox.showerror("Could not launch", str(exc))

    buttons = ttk.Frame(main)
    buttons.grid(row=row, column=0, columnspan=3, sticky="ew", pady=(8, 0))
    ttk.Button(buttons, text="Defaults", command=defaults).pack(side="left")
    ttk.Button(buttons, text="Save settings", command=save).pack(side="left", padx=8)
    play = ttk.Button(buttons, text="Play", command=start)
    play.pack(side="right")
    root.mainloop()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game_dir", nargs="?", help="Installed GOTY data folder")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--run", action="store_true", help="Launch with saved settings; no GUI")
    mode.add_argument("--print-command", action="store_true", help="Show launch command; do not launch")
    args = parser.parse_args()
    warning = None
    try:
        settings = load_settings(settings_path())
    except (OSError, ValueError) as exc:
        if args.run or args.print_command:
            parser.error(f"Cannot load settings: {exc}")
        settings = DEFAULTS.copy()
        warning = f"Could not load saved settings: {exc}. Defaults loaded."
    if args.game_dir:
        settings["game_dir"] = args.game_dir
    if args.run or args.print_command:
        try:
            cmd, env, remove = launch_spec(settings, has_stage7())
            if args.print_command:
                print(shell_preview(cmd, env, remove))
            else:
                os.execve(cmd[0], cmd, child_environment(env, remove))
        except (ValueError, OSError) as exc:
            parser.error(str(exc))
    else:
        graphical(settings, warning)

if __name__ == "__main__":
    main()
