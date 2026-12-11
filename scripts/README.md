# Screenshot annotate helper

`shot-annotate.py` asks the XDG desktop portal for an interactive screenshot
and opens the file GNOME saved in the first available annotator:

1. `ksnip` (preferred)
2. `satty -f`
3. `swappy -f`

No temporary copy is made: the image that GNOME stores in
`~/Pictures/Screenshots` is opened directly.

## Usage with GNOME

Install the script and bind a custom keyboard shortcut (for example `Print`)
to:

```sh
python3 ~/bin/shot-annotate.py
```

## ksnip launcher for the customized build

This fork is usually started through a small launcher that forces XWayland:

```sh
#!/bin/sh
exec env QT_QPA_PLATFORM=xcb QT_IM_MODULE=ibus /path/to/ksnip-custom "$@"
```

Two reasons for XWayland (`xcb`):

- the Qt5 Wayland platform plugin can abort during window teardown with the
  fixed annotation layout;
- the Qt5 ibus input-context plugin is available there, so text annotations
  can use the system input method.

Put the launcher in front of the system `ksnip` in `PATH` (for example
`~/bin/ksnip`).

## Annotation workflow

- the image is opened with the last used window size and scaled to fit once;
- `Copy`/`Ctrl+C` copies to the clipboard and keeps the window open;
- `Esc`, the window close button and `Shift+Esc` copy the image, save it when
  it has been modified and close the window.
