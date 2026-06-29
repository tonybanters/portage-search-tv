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
| `enter`  | print the selected package and exit |
| `ctrl-s` | open the ebuild source (gitweb) in browser |
