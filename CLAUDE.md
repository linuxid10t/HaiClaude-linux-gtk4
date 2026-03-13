# HaiClaude (Linux/GTK4)

Native GTK4 GUI launcher for [Claude Code](https://docs.anthropic.com/en/docs/claude-code) (the Anthropic CLI).

## Project Overview

This is a port of the Qt6 version (`~/Programming/HaiClaude-linux-qt6`) to GTK4. The launcher provides a graphical interface for launching Claude Code with different configuration options.

## Features

- **Cloud mode** — launches Claude Code using OAuth or existing `ANTHROPIC_API_KEY` environment variable
  - Model selection: Opus, Sonnet, or Haiku
- **API mode** — launches with custom API configuration
  - API URL (defaults to Anthropic's API)
  - API Key (masked input with peek icon)
  - Optional model overrides for Opus/Sonnet/Haiku defaults
  - Optional `--model` flag override
- **Working directory** picker with Browse button
- **Persistent settings** saved to `~/.config/haiclaude/config`
- **Terminal detection** — finds available terminal emulator or runs directly if already in a terminal

## Build

```sh
cmake -B build && cmake --build build
```

## Run

```sh
./build/haiclaude
```

## Architecture

```
main.c              — GtkApplication setup, pending exec handling
launcher_window.c   — UI construction, event handlers, command building
launcher_window.h   — LauncherWindow struct with all widget pointers
config.c            — GKeyFile-based settings persistence
config.h            — AppConfig struct definition
terminal_utils.c    — Terminal emulator detection
terminal_utils.h    — find_terminal_executable() declaration
```

## Key Implementation Notes

### GTK4 API Differences from GTK3
- Use `#include <gtk/gtk.h>` (not `<gtk-4.0/gtk/gtk.h>`)
- Radio buttons: `gtk_check_button_new_with_label()` + `gtk_check_button_set_group()`
- Layout: `gtk_box_append()` instead of `gtk_box_pack_start()`
- Text entry: `gtk_editable_get_text()` / `gtk_editable_set_text()`
- File dialogs: async `GtkFileDialog` with callbacks (no blocking `gtk_dialog_run`)
- Alerts: `GtkAlertDialog` (GTK 4.10+)

### Window Resizing on Wayland
Wayland compositors don't allow applications to shrink their own windows. The solution is using a `GtkNotebook` with tabs — each tab page sizes independently, and GTK handles the resize naturally when switching tabs.

### Mode Selection
Uses a `GtkNotebook` with two tabs:
- Page 0: Cloud mode (Model frame)
- Page 1: API mode (API settings)

### Settings Storage
Uses GKeyFile format at `~/.config/haiclaude/config`. API key is only saved if "Remember key" is checked.

### Command Building
- Cloud mode: `unset ANTHROPIC_API_KEY && claude --model {opus|sonnet|haiku}`
- API mode: Sets `ANTHROPIC_BASE_URL`, `ANTHROPIC_API_KEY`, optional model env vars, and optional `--model` flag
- API mode also backs up/restores credentials file via trap

## Requirements

- Linux
- GTK4
- CMake 3.16+
- C11 compiler
- Claude Code CLI (`claude`)

## License

MIT
