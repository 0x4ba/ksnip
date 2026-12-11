#!/bin/sh
# GNOME Wayland: take an interactive area screenshot and annotate it with ksnip.
#
# ksnip uses the XDG desktop portal itself on Wayland, so no external
# screenshot tool or D-Bus client is needed. The portal UI lets you select an
# area/window/screen, after which ksnip opens the saved image in the editor.
# Closing the editor saves the annotated image and copies it to the clipboard.

set -u

if [ -x "$HOME/.local/bin/ksnip" ]; then
	exec "$HOME/.local/bin/ksnip" --rectarea
fi

if command -v ksnip >/dev/null 2>&1; then
	exec ksnip --rectarea
fi

printf '%s\n' "ksnip not found in ~/.local/bin or PATH" >&2
exit 1
