# portage-search-tv

inspired by [nix-search-tv](https://github.com/3timeslazy/nix-search-tv), but for portage. 

```sh
psearch print | fzf --preview 'psearch preview {}'
```

- `psearch print` — list every `<category>/<pkg>` atom in the configured repos
- `psearch preview <atom>` — render the preview pane for one atom
- `psearch source <atom>` — print the ebuild source URL (gitweb, or packages.gentoo.org for overlays)
- `pt` — the fzf frontend (bash) that wires the above together with the keybindings below

### Install

```sh
make
sudo make install          # PREFIX=/usr/local by default; DESTDIR honoured
```

`pt` needs `fzf` and `emerge`; `ctrl-u` uses `equery` from `app-portage/gentoolkit` when present.
Overrides: `PT_SUDO` (default `sudo`, falls back to `doas`), `PAGER`, `BROWSER`, `PSEARCH_REPO`, `PSEARCH_VDB`.


### Keybindings (`pt`)

| Key | Action |
|-----|--------|
| `enter`  | install the selection (`sudo emerge -av`) |
| `tab`    | multi-select — enter installs everything marked |
| `ctrl-p` | pretend (`emerge -pv`, paged) |
| `ctrl-u` | local USE flags (`equery uses`, falls back to `emerge -pv`) |
| `ctrl-s` | open the ebuild source (gitweb) in browser |
| `esc` / `ctrl-c` | quit |
