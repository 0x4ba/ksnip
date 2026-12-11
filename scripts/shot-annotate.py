#!/usr/bin/env python3
# GNOME Wayland: 交互选区截图 → 交给标注工具
import os, shutil, subprocess, sys
import gi
gi.require_version("GLib", "2.0")
from gi.repository import Gio, GLib

# 标注工具（文件路径作为最后一个参数传入）。
# ksnip: Qt5，文字标注走 QGraphicsItem 的 inputMethodEvent，ibus/rime 可用。
# satty: 想用就改成 ["satty", "-f"]。
# swappy: 1.5.1 的文字工具是纯 canvas 实现，没有 IM context，只能输入 ASCII。
_HERE = os.path.dirname(os.path.abspath(__file__))
_CANDIDATES = [
    [os.path.join(_HERE, "ksnip")],                    # 与本脚本同目录的 ksnip
    [os.path.expanduser("~/.local/bin/ksnip")],        # 本地安装的定制 ksnip
    ["ksnip"],          # PATH 中的 ksnip <image>
    ["satty", "-f"],    # satty -f <image>
    ["swappy", "-f"],  # 无输入法支持，仅兜底
]
ANNOTATOR = next((c for c in _CANDIDATES if shutil.which(c[0])), None)
if ANNOTATOR is None:
    sys.exit("没有可用的标注工具：请装 ksnip（sudo apt install ksnip）或 satty")

def main():
    bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    token = "shot%d" % GLib.get_monotonic_time()
    sender = bus.get_unique_name()[1:].replace(".", "_")
    handle = "/org/freedesktop/portal/desktop/request/%s/%s" % (sender, token)

    loop, result = GLib.MainLoop(), {}

    def on_response(_c, _s, _p, _i, _sig, params):
        code, results = params.unpack()
        result["code"] = code
        if code == 0:
            result["uri"] = results.get("uri")
        loop.quit()

    sub = bus.signal_subscribe(
        "org.freedesktop.portal.Desktop", "org.freedesktop.portal.Request",
        "Response", handle, None, Gio.DBusSignalFlags.NONE, on_response)

    bus.call_sync(
        "org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.Screenshot", "Screenshot",
        GLib.Variant("(sa{sv})", ("", {
            "handle_token": GLib.Variant("s", token),
            "interactive": GLib.Variant("b", True),
            "modal":       GLib.Variant("b", True),
        })), None, Gio.DBusCallFlags.NONE, -1, None)

    loop.run()
    bus.signal_unsubscribe(sub)

    if result.get("code") != 0 or not result.get("uri"):
        return 1                      # 1 = 用户取消

    # 直接使用 GNOME 已保存的原图，不再复制临时文件。
    image = GLib.filename_from_uri(result["uri"])[0]
    subprocess.run(ANNOTATOR + [image])
    return 0

sys.exit(main())