# Native themes

Theme implementations live here instead of under `ui/`.

- `CoreMonitor/`: Core Monitor renderer and shared layout components.
- `Modern/`: Modern visual mode. It currently shares the renderer and page components in `CoreMonitor/`; the mode has a separate palette, icon treatment, and layout branches there.
- `Windows98/`: Windows 98 renderer, assets, controls, and components.
- `Shared/`: theme manifest support used by more than one theme.

Theme image assets live in the sibling `Monix/themes/` directory.
