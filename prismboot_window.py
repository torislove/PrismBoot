#!/usr/bin/env python3
"""Native GTK 3 + WebKit2 desktop window for PrismBoot.

Completely isolated from Chrome, Chromium, Firefox, Brave, and Edge:
- Never reads, writes, or locks any browser profile or SingletonLock.
- Uses its own private WebKit data directory under ~/.local/share/prismboot/webkit-data.
- Opens external links (GitHub, scraper.co.in, Razorpay) in the user's normal
  default browser only when clicked.
- Runs as a single native desktop app (com.prismboot.app) with its own dock icon.
"""
from __future__ import annotations

import os
import signal
import sys
from pathlib import Path
from urllib.parse import urlparse

APP_ID = "com.prismboot.app"
DEFAULT_URL = "http://127.0.0.1:8786/app"
ALLOWED_HOSTS = {"127.0.0.1:8786", "localhost:8786"}


def _load_toolkit():
    import gi

    gi.require_version("Gdk", "3.0")
    gi.require_version("Gtk", "3.0")
    wk_ver = None
    for ver in ("4.1", "4.0"):
        try:
            gi.require_version("WebKit2", ver)
            wk_ver = ver
            break
        except ValueError:
            continue
    if wk_ver is None:
        raise ImportError("WebKit2 4.1/4.0 typelib not installed")

    from gi.repository import Gdk, Gio, GLib, Gtk, WebKit2

    return Gdk, Gio, GLib, Gtk, WebKit2, wk_ver


def _is_local_app_url(uri: str) -> bool:
    if not uri:
        return False
    parsed = urlparse(uri)
    if parsed.scheme == "http" and parsed.netloc in ALLOWED_HOSTS:
        return True
    return uri.startswith("about:blank")


def _open_external(Gio, uri: str) -> None:
    parsed = urlparse(uri)
    if parsed.scheme not in {"http", "https"}:
        return
    try:
        Gio.AppInfo.launch_default_for_uri(uri, None)
    except Exception:
        pass


def main() -> int:
    if "--check" in sys.argv[1:]:
        try:
            _, _, _, _, WebKit2, wk_ver = _load_toolkit()
            print(
                f"GTK3+WebKit2 {wk_ver} "
                f"({WebKit2.get_major_version()}.{WebKit2.get_minor_version()})"
            )
            return 0
        except Exception as exc:
            print(f"unavailable: {exc}", file=sys.stderr)
            return 1

    url = os.environ.get("PRISMBOOT_APP_URL", DEFAULT_URL)
    if not _is_local_app_url(url):
        url = DEFAULT_URL

    app_dir = Path(os.environ.get("PRISMBOOT_HOME") or Path(__file__).resolve().parent)
    icon_path = app_dir / "assets" / "prism.svg"
    data_home = Path(os.environ.get("XDG_DATA_HOME") or (Path.home() / ".local" / "share"))
    wk_data_dir = data_home / "prismboot" / "webkit-data"
    wk_cache_dir = data_home / "prismboot" / "webkit-cache"
    wk_data_dir.mkdir(parents=True, exist_ok=True)
    wk_cache_dir.mkdir(parents=True, exist_ok=True)

    Gdk, Gio, GLib, Gtk, WebKit2, _ = _load_toolkit()
    GLib.set_prgname(APP_ID)
    GLib.set_application_name("PrismBoot")

    class PrismBootApp(Gtk.Application):
        def __init__(self) -> None:
            super().__init__(
                application_id=APP_ID,
                flags=Gio.ApplicationFlags.FLAGS_NONE,
            )
            self.window = None
            self.webview = None

        def do_activate(self) -> None:
            if self.window is not None:
                self.window.present()
                return

            win = Gtk.ApplicationWindow(application=self, title="PrismBoot")
            win.set_default_size(1160, 820)
            win.set_size_request(760, 560)
            win.set_position(Gtk.WindowPosition.CENTER)
            try:
                win.set_wmclass("prismboot", APP_ID)
            except Exception:
                pass
            if icon_path.is_file():
                try:
                    win.set_icon_from_file(str(icon_path))
                except Exception:
                    pass

            # Private WebKit storage — completely separate from every browser
            data_mgr = WebKit2.WebsiteDataManager(
                base_data_directory=str(wk_data_dir),
                base_cache_directory=str(wk_cache_dir),
            )
            context = WebKit2.WebContext.new_with_website_data_manager(data_mgr)

            settings = WebKit2.Settings()
            settings.set_enable_javascript(True)
            settings.set_enable_smooth_scrolling(True)
            settings.set_enable_developer_extras(False)
            settings.set_enable_write_console_messages_to_stdout(False)
            settings.set_hardware_acceleration_policy(
                WebKit2.HardwareAccelerationPolicy.ON_DEMAND
            )

            webview = WebKit2.WebView.new_with_context(context)
            webview.set_settings(settings)

            # Dark backdrop prevents any white flash on startup
            bg = Gdk.RGBA()
            bg.parse("#050918")
            webview.set_background_color(bg)

            def on_decide_policy(_view, decision, decision_type):
                if decision_type in (
                    WebKit2.PolicyDecisionType.NAVIGATION_ACTION,
                    WebKit2.PolicyDecisionType.NEW_WINDOW_ACTION,
                ):
                    nav = decision.get_navigation_action()
                    req = nav.get_request() if nav else None
                    uri = req.get_uri() if req else ""
                    if _is_local_app_url(uri):
                        if decision_type == WebKit2.PolicyDecisionType.NEW_WINDOW_ACTION:
                            webview.load_uri(uri)
                            decision.ignore()
                            return True
                        return False
                    if uri.startswith(("http://", "https://")):
                        _open_external(Gio, uri)
                    decision.ignore()
                    return True
                return False

            def on_create(_view, nav_action):
                req = nav_action.get_request()
                uri = req.get_uri() if req else ""
                if _is_local_app_url(uri):
                    webview.load_uri(uri)
                elif uri.startswith(("http://", "https://")):
                    _open_external(Gio, uri)
                return None

            def on_load_failed(_view, _event, failing_uri, error):
                msg = GLib.markup_escape_text(str(error.message if error else "Connection refused"))
                safe_uri = GLib.markup_escape_text(failing_uri or url)
                html = f"""<!doctype html><html><head><meta charset="utf-8"><style>
                body{{margin:0;height:100vh;display:grid;place-items:center;
                  background:#050918;color:#eef6ff;font:15px/1.5 system-ui,sans-serif;text-align:center}}
                .box{{max-width:460px;padding:28px;border-radius:20px;
                  background:rgba(18,30,62,.85);border:1px solid rgba(170,220,255,.3)}}
                button{{margin-top:16px;padding:10px 22px;border-radius:12px;border:none;
                  background:linear-gradient(135deg,#67e8f9,#38bdf8);color:#06213c;font-weight:700;cursor:pointer}}
                </style></head><body><div class="box">
                  <h2>Starting PrismBoot service…</h2>
                  <p>Could not reach <code>{safe_uri}</code> yet.<br>{msg}</p>
                  <button onclick="location.href='{DEFAULT_URL}'">Try Again</button>
                </div></body></html>"""
                webview.load_html(html, DEFAULT_URL)
                return True

            webview.connect("decide-policy", on_decide_policy)
            webview.connect("create", on_create)
            webview.connect("load-failed", on_load_failed)

            win.add(webview)
            self.window = win
            self.webview = webview
            win.show_all()
            webview.load_uri(url)

    app = PrismBootApp()

    def _on_sig(*_args):
        app.quit()
        return GLib.SOURCE_REMOVE

    for sig in (signal.SIGINT, signal.SIGTERM):
        try:
            GLib.unix_signal_add(GLib.PRIORITY_DEFAULT, sig, _on_sig)
        except Exception:
            pass

    return app.run(None)


if __name__ == "__main__":
    raise SystemExit(main())
