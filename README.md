# portage-search-tv

inspired by [nix-search-tv](https://github.com/3timeslazy/nix-search-tv), but for portage. 

```sh
psearch print | fzf --preview 'psearch preview {}'
```

- `psearch print` 
- `psearch preview <package>` 
- `pt` 


### Keybindings (`pt`)

| Key | Action |
|-----|--------|
| `enter`  | install the selection (`sudo emerge -av`) |
| `tab`    | multi-select — enter installs everything marked |
| `ctrl-p` | pretend (`emerge -pv`, paged) |
| `ctrl-u` | local USE flags (`equery uses`, falls back to `emerge -pv`) |
| `ctrl-s` | open the ebuild source (gitweb) in browser |
| `esc` / `ctrl-c` | quit |
