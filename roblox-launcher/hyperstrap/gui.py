"""HyperStrap window (customtkinter)."""
import os
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path
from tkinter import filedialog, messagebox

import customtkinter as ctk

from . import cache, config, fastflags, launcher, mods, paths, protocol

ACCENT = "#7c4dff"

try:
    from PIL import Image
except ImportError:  # previews are optional
    Image = None


def open_folder(p: Path) -> None:
    p.mkdir(parents=True, exist_ok=True)
    if sys.platform == "win32":
        os.startfile(p)  # noqa
    else:
        subprocess.Popen(["xdg-open", str(p)])


class App(ctk.CTk):
    def __init__(self):
        super().__init__()
        paths.ensure_dirs()
        self.s = config.load_settings()
        self.title("HyperStrap")
        self.geometry("880x600")
        self.minsize(760, 520)
        ctk.set_appearance_mode("dark")

        self.tabs = ctk.CTkTabview(self, segmented_button_selected_color=ACCENT)
        self.tabs.pack(fill="both", expand=True, padx=12, pady=12)
        self._build_play(self.tabs.add("Играть"))
        self._build_look(self.tabs.add("Небо и вид"))
        self._build_flags(self.tabs.add("FastFlags"))
        self._build_assets(self.tabs.add("Ассеты"))
        self._build_settings(self.tabs.add("Настройки"))

    # ---------- helpers ----------
    def save(self) -> None:
        config.save_settings(self.s)

    def ui(self, fn, *a, **kw) -> None:
        """Run fn on the Tk thread."""
        self.after(0, lambda: fn(*a, **kw))

    # ---------- Играть ----------
    def _build_play(self, tab):
        ctk.CTkLabel(tab, text="HYPERSTRAP", font=ctk.CTkFont(size=42, weight="bold"),
                     text_color=ACCENT).pack(pady=(40, 4))
        ctk.CTkLabel(tab, text="Свой лаунчер Roblox: небо, шрифты, курсор, FastFlags и замена ассетов",
                     text_color="gray70").pack()
        self.play_btn = ctk.CTkButton(tab, text="▶  Играть", height=54, width=260,
                                      font=ctk.CTkFont(size=20, weight="bold"),
                                      fg_color=ACCENT, command=self.on_play)
        self.play_btn.pack(pady=30)
        self.progress = ctk.CTkProgressBar(tab, width=420, progress_color=ACCENT)
        self.progress.set(0)
        self.progress.pack()
        self.status = ctk.CTkLabel(tab, text=self._version_text(), text_color="gray70")
        self.status.pack(pady=8)
        ctk.CTkLabel(tab, text="Подсказка: включи «Открывать игры из браузера» во вкладке Настройки —\n"
                               "тогда кнопка «Играть» на roblox.com тоже пойдёт через HyperStrap.",
                     text_color="gray55", justify="center").pack(side="bottom", pady=16)

    def _version_text(self) -> str:
        v = launcher.current_version_dir()
        return f"Клиент: {v.name}" if v else "Клиент ещё не установлен — скачается при первом запуске"

    def _set_progress(self, msg: str, p: float):
        self.status.configure(text=msg)
        self.progress.set(max(0.0, min(1.0, p)))

    def on_play(self):
        self.save()
        self.play_btn.configure(state="disabled")

        def work():
            try:
                launcher.launch(self.s, "", lambda m, p: self.ui(self._set_progress, m, p), wait=False)
            except Exception as e:
                self.ui(messagebox.showerror, "HyperStrap", str(e))
                self.ui(self._set_progress, "Ошибка", 0)
                self.ui(self.play_btn.configure, state="normal")
                return
            self.ui(self._set_progress, "Roblox запущен", 1.0)
            # with asset rules the window stays open: it keeps the replacements in place
            if self.s.close_launcher_on_start and not self.s.cache_rules:
                self.ui(self.destroy)
            else:
                self.ui(self.play_btn.configure, state="normal")

        threading.Thread(target=work, daemon=True).start()

    # ---------- Небо и вид ----------
    def _build_look(self, tab):
        tab.grid_columnconfigure(1, weight=1)
        row = 0

        def label(text):
            nonlocal row
            ctk.CTkLabel(tab, text=text, anchor="w").grid(row=row, column=0, sticky="w", padx=8, pady=10)

        label("Небо (sky pack)")
        self.sky_menu = ctk.CTkOptionMenu(tab, values=["Стандартное"], command=self.on_sky,
                                          fg_color=ACCENT, button_color=ACCENT)
        self.sky_menu.grid(row=row, column=1, sticky="ew", padx=8)
        ctk.CTkButton(tab, text="Импорт…", width=90, command=self.import_sky).grid(row=row, column=2, padx=4)
        ctk.CTkButton(tab, text="Папка", width=70,
                      command=lambda: open_folder(paths.SKYPACKS)).grid(row=row, column=3, padx=4)
        self._refresh_sky()
        row += 1

        label("Курсор (.png)")
        self.cursor_lbl = ctk.CTkLabel(tab, text=self.s.cursor_png or "Стандартный", anchor="w")
        self.cursor_lbl.grid(row=row, column=1, sticky="ew", padx=8)
        ctk.CTkButton(tab, text="Выбрать…", width=90, command=self.pick_cursor).grid(row=row, column=2, padx=4)
        ctk.CTkButton(tab, text="Сброс", width=70, command=self.clear_cursor).grid(row=row, column=3, padx=4)
        row += 1

        label("Шрифт (.ttf/.otf)")
        self.font_lbl = ctk.CTkLabel(tab, text=self.s.custom_font or "Стандартный", anchor="w")
        self.font_lbl.grid(row=row, column=1, sticky="ew", padx=8)
        ctk.CTkButton(tab, text="Выбрать…", width=90, command=self.pick_font).grid(row=row, column=2, padx=4)
        ctk.CTkButton(tab, text="Сброс", width=70, command=self.clear_font).grid(row=row, column=3, padx=4)
        row += 1

        label("Свои моды")
        ctk.CTkLabel(tab, text="Любые файлы в папке Mods копируются поверх клиента\n"
                               "(повтори структуру, напр. content/sounds/ouch.ogg)",
                     anchor="w", justify="left", text_color="gray70").grid(row=row, column=1, sticky="w", padx=8)
        ctk.CTkButton(tab, text="Открыть Mods", width=164,
                      command=lambda: open_folder(paths.MODS)).grid(row=row, column=2, columnspan=2, padx=4)
        row += 1

        ctk.CTkLabel(tab, text="Небо из пака видно в играх без собственного Sky. Если в игре своё небо —\n"
                               "замени его текстуры во вкладке «Ассеты». Изменения применятся при следующем запуске.",
                     text_color="gray55", justify="left").grid(row=row, column=0, columnspan=4, sticky="w",
                                                               padx=8, pady=24)

    def _refresh_sky(self):
        packs = mods.list_sky_packs()
        self.sky_menu.configure(values=["Стандартное"] + packs)
        self.sky_menu.set(self.s.sky_pack if self.s.sky_pack in packs else "Стандартное")

    def on_sky(self, value):
        self.s.sky_pack = "" if value == "Стандартное" else value
        self.save()

    def import_sky(self):
        src = filedialog.askdirectory(title="Папка с файлами sky512_*.tex")
        if not src:
            return
        src = Path(src)
        texs = list(src.glob("*.tex"))
        if not texs:
            messagebox.showwarning("HyperStrap", "В папке нет .tex файлов (sky512_bk.tex, sky512_up.tex …)")
            return
        dest = paths.SKYPACKS / src.name
        dest.mkdir(parents=True, exist_ok=True)
        for f in texs:
            shutil.copy2(f, dest / f.name)
        self.s.sky_pack = src.name
        self.save()
        self._refresh_sky()

    def pick_cursor(self):
        f = filedialog.askopenfilename(filetypes=[("PNG", "*.png")])
        if f:
            self.s.cursor_png = f
            self.cursor_lbl.configure(text=f)
            self.save()

    def clear_cursor(self):
        self.s.cursor_png = ""
        self.cursor_lbl.configure(text="Стандартный")
        self.save()

    def pick_font(self):
        f = filedialog.askopenfilename(filetypes=[("Шрифты", "*.ttf *.otf")])
        if f:
            self.s.custom_font = f
            self.font_lbl.configure(text=f)
            self.save()

    def clear_font(self):
        self.s.custom_font = ""
        self.font_lbl.configure(text="Стандартный")
        self.save()

    # ---------- FastFlags ----------
    def _build_flags(self, tab):
        tab.grid_columnconfigure(1, weight=1)
        tab.grid_rowconfigure(len(fastflags.PRESETS) + 1, weight=1)
        self.preset_menus = {}
        for i, title in enumerate(fastflags.PRESETS):
            ctk.CTkLabel(tab, text=title, anchor="w").grid(row=i, column=0, sticky="w", padx=8, pady=4)
            menu = ctk.CTkOptionMenu(tab, values=list(fastflags.PRESETS[title][1]),
                                     command=lambda v, t=title: self.on_preset(t, v),
                                     fg_color=ACCENT, button_color=ACCENT)
            menu.grid(row=i, column=1, sticky="w", padx=8)
            self.preset_menus[title] = menu
        n = len(fastflags.PRESETS)
        ctk.CTkLabel(tab, text="JSON (все флаги):", anchor="w").grid(row=n, column=0, sticky="w", padx=8, pady=(12, 0))
        self.flags_box = ctk.CTkTextbox(tab, font=ctk.CTkFont(family="Consolas", size=13))
        self.flags_box.grid(row=n + 1, column=0, columnspan=2, sticky="nsew", padx=8, pady=6)
        bar = ctk.CTkFrame(tab, fg_color="transparent")
        bar.grid(row=n + 2, column=0, columnspan=2, sticky="ew", padx=8)
        ctk.CTkButton(bar, text="Сохранить JSON", fg_color=ACCENT, command=self.save_flags_json).pack(side="left")
        ctk.CTkButton(bar, text="Очистить всё", command=self.clear_flags).pack(side="left", padx=8)
        ctk.CTkLabel(bar, text="Roblox принимает только флаги из своего allowlist — остальные игнорируются.",
                     text_color="gray55").pack(side="left", padx=8)
        self._refresh_flags()

    def _refresh_flags(self):
        import json
        for title, menu in self.preset_menus.items():
            menu.set(fastflags.current_option(self.s.fast_flags, title))
        self.flags_box.delete("1.0", "end")
        self.flags_box.insert("1.0", json.dumps(self.s.fast_flags, indent=2))

    def on_preset(self, title, value):
        self.s.fast_flags = fastflags.apply_preset(self.s.fast_flags, title, value)
        self.save()
        self._refresh_flags()

    def save_flags_json(self):
        try:
            self.s.fast_flags = fastflags.parse_json(self.flags_box.get("1.0", "end"))
        except ValueError as e:
            messagebox.showerror("HyperStrap", f"Ошибка в JSON:\n{e}")
            return
        self.save()
        self._refresh_flags()

    def clear_flags(self):
        self.s.fast_flags = {}
        self.save()
        self._refresh_flags()

    # ---------- Ассеты (как Fleasion) ----------
    FILTERS = {
        "Картинки": {"png", "jpg", "ktx", "dds"},
        "Звуки": {"ogg", "mp3", "wav"},
        "Модели/меши": {"rbxm", "rbxmx", "mesh"},
        "Все": None,
    }

    def _build_assets(self, tab):
        top = ctk.CTkFrame(tab, fg_color="transparent")
        top.pack(fill="x")
        self.asset_filter = ctk.CTkOptionMenu(top, values=list(self.FILTERS), fg_color=ACCENT,
                                              button_color=ACCENT, command=lambda _: self.refresh_assets())
        self.asset_filter.pack(side="left")
        ctk.CTkButton(top, text="⟳ Обновить", width=110, command=self.refresh_assets).pack(side="left", padx=8)
        self.cache_lbl = ctk.CTkLabel(top, text="", text_color="gray60")
        self.cache_lbl.pack(side="left", padx=8)

        ctk.CTkLabel(tab, text="Зайди в игру, потом нажми «Обновить»: новые файлы кэша — сверху. "
                               "Замена видна только тебе.", text_color="gray55").pack(anchor="w", pady=(6, 0))
        self.asset_list = ctk.CTkScrollableFrame(tab)
        self.asset_list.pack(fill="both", expand=True, pady=6)

        ctk.CTkLabel(tab, text="Активные замены:", anchor="w").pack(anchor="w")
        self.rules_list = ctk.CTkScrollableFrame(tab, height=110)
        self.rules_list.pack(fill="x")
        self._thumbs = []
        self._refresh_rules()

    def refresh_assets(self):
        for w in self.asset_list.winfo_children():
            w.destroy()
        self._thumbs.clear()
        cdir = cache.find_cache_dir(self.s.cache_dir)
        if not cdir:
            self.cache_lbl.configure(text="Кэш Roblox не найден — сначала зайди в любую игру")
            return
        self.cache_lbl.configure(text=str(cdir))
        kinds = self.FILTERS[self.asset_filter.get()]

        def work():
            entries = cache.scan(cdir, kinds, limit=120)
            self.ui(self._fill_assets, entries)

        threading.Thread(target=work, daemon=True).start()

    def _thumb(self, e: cache.CacheEntry):
        if Image is None or e.kind not in ("png", "jpg"):
            return None
        try:
            import io
            img = Image.open(io.BytesIO(cache.asset_bytes(e)))
            img.thumbnail((48, 48))
            t = ctk.CTkImage(light_image=img, dark_image=img, size=img.size)
            self._thumbs.append(t)
            return t
        except Exception:
            return None

    def _fill_assets(self, entries):
        if not entries:
            ctk.CTkLabel(self.asset_list, text="Ничего не найдено").pack(pady=20)
        for e in entries:
            row = ctk.CTkFrame(self.asset_list)
            row.pack(fill="x", pady=2)
            ctk.CTkLabel(row, text="", image=self._thumb(e), width=52).pack(side="left", padx=4)
            mark = " ★" if e.name in self.s.cache_rules else ""
            info = f"{e.name[:24]}{mark}\n{e.kind.upper()} · {e.size // 1024} КБ · " \
                   f"{time.strftime('%H:%M:%S', time.localtime(e.mtime))}"
            ctk.CTkLabel(row, text=info, anchor="w", justify="left").pack(side="left", padx=6)
            ctk.CTkButton(row, text="Заменить…", width=96, fg_color=ACCENT,
                          command=lambda e=e: self.replace_asset(e)).pack(side="right", padx=4)
            ctk.CTkButton(row, text="Сохранить", width=90,
                          command=lambda e=e: self.export_asset(e)).pack(side="right", padx=4)

    def replace_asset(self, e: cache.CacheEntry):
        f = filedialog.askopenfilename(title=f"Чем заменить ({e.kind})")
        if not f:
            return
        stored = cache.store_replacement(Path(f))
        self.s.cache_rules[e.name] = str(stored)
        self.save()
        cache.apply_one(e.path, stored)
        self._refresh_rules()
        self.refresh_assets()

    def export_asset(self, e: cache.CacheEntry):
        ext = "" if e.kind == "?" else "." + e.kind
        f = filedialog.asksaveasfilename(initialfile=e.name[:16] + ext)
        if f:
            cache.export(e, Path(f))

    def _refresh_rules(self):
        for w in self.rules_list.winfo_children():
            w.destroy()
        if not self.s.cache_rules:
            ctk.CTkLabel(self.rules_list, text="Пока нет", text_color="gray55").pack(anchor="w")
        for name, repl in list(self.s.cache_rules.items()):
            row = ctk.CTkFrame(self.rules_list, fg_color="transparent")
            row.pack(fill="x")
            ctk.CTkLabel(row, text=f"{name[:24]}  →  {Path(repl).name}", anchor="w").pack(side="left", padx=4)
            ctk.CTkButton(row, text="Убрать", width=70,
                          command=lambda n=name: self.remove_rule(n)).pack(side="right", padx=4)

    def remove_rule(self, name):
        self.s.cache_rules.pop(name, None)
        self.save()
        cdir = cache.find_cache_dir(self.s.cache_dir)
        if cdir:
            cache.drop_cached(cdir, name)
        self._refresh_rules()

    # ---------- Настройки ----------
    def _build_settings(self, tab):
        self.proto_var = ctk.BooleanVar(value=protocol.is_registered())
        ctk.CTkSwitch(tab, text="Открывать игры из браузера через HyperStrap (roblox-player://)",
                      variable=self.proto_var, command=self.on_protocol,
                      progress_color=ACCENT).pack(anchor="w", padx=8, pady=8)

        self.upd_var = ctk.BooleanVar(value=self.s.auto_update)
        ctk.CTkSwitch(tab, text="Автообновление клиента Roblox", variable=self.upd_var,
                      command=lambda: self._set("auto_update", self.upd_var.get()),
                      progress_color=ACCENT).pack(anchor="w", padx=8, pady=8)

        self.close_var = ctk.BooleanVar(value=self.s.close_launcher_on_start)
        ctk.CTkSwitch(tab, text="Закрывать окно после запуска игры", variable=self.close_var,
                      command=lambda: self._set("close_launcher_on_start", self.close_var.get()),
                      progress_color=ACCENT).pack(anchor="w", padx=8, pady=8)

        row = ctk.CTkFrame(tab, fg_color="transparent")
        row.pack(fill="x", padx=8, pady=8)
        ctk.CTkLabel(row, text="Папка кэша (пусто = авто):").pack(side="left")
        self.cache_entry = ctk.CTkEntry(row, width=420)
        self.cache_entry.insert(0, self.s.cache_dir)
        self.cache_entry.pack(side="left", padx=8)
        ctk.CTkButton(row, text="OK", width=50,
                      command=lambda: self._set("cache_dir", self.cache_entry.get().strip())).pack(side="left")

        bar = ctk.CTkFrame(tab, fg_color="transparent")
        bar.pack(fill="x", padx=8, pady=16)
        ctk.CTkButton(bar, text="Папка HyperStrap", command=lambda: open_folder(paths.ROOT)).pack(side="left")
        ctk.CTkButton(bar, text="Переустановить клиент", fg_color="#a33",
                      command=self.reinstall).pack(side="left", padx=8)

    def _set(self, key, value):
        setattr(self.s, key, value)
        self.save()

    def on_protocol(self):
        if sys.platform != "win32":
            messagebox.showinfo("HyperStrap", "Работает только на Windows")
            self.proto_var.set(False)
            return
        try:
            protocol.register() if self.proto_var.get() else protocol.unregister()
        except OSError as e:
            messagebox.showerror("HyperStrap", str(e))

    def reinstall(self):
        if not messagebox.askyesno("HyperStrap", "Удалить скачанный клиент? Он скачается заново при запуске."):
            return
        shutil.rmtree(paths.VERSIONS, ignore_errors=True)
        state = config.load_state()
        state.pop("version", None)
        config.save_state(state)
        self.status.configure(text=self._version_text())


class LaunchWindow(ctk.CTk):
    """Small splash shown when a game is opened from the browser."""

    def __init__(self, uri: str):
        super().__init__()
        ctk.set_appearance_mode("dark")
        self.title("HyperStrap")
        self.geometry("420x150")
        self.resizable(False, False)
        ctk.CTkLabel(self, text="HYPERSTRAP", font=ctk.CTkFont(size=24, weight="bold"),
                     text_color=ACCENT).pack(pady=(18, 6))
        self.msg = ctk.CTkLabel(self, text="Подготовка…")
        self.msg.pack()
        self.bar = ctk.CTkProgressBar(self, width=360, progress_color=ACCENT)
        self.bar.set(0)
        self.bar.pack(pady=10)
        threading.Thread(target=self._work, args=(uri,), daemon=True).start()

    def _set(self, m, p):
        self.msg.configure(text=m)
        self.bar.set(max(0.0, min(1.0, p)))

    def _work(self, uri):
        s = config.load_settings()
        try:
            proc = launcher.launch(s, uri, lambda m, p: self.after(0, self._set, m, p), wait=False)
        except Exception as e:
            self.after(0, messagebox.showerror, "HyperStrap", str(e))
            self.after(0, self.destroy)
            return
        if s.cache_rules:
            # hide the window but keep running so asset replacements stay in place
            self.after(1500, self.withdraw)
            proc.wait()
        else:
            time.sleep(1.5)
        self.after(0, self.destroy)
