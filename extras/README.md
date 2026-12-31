# extras

- `man/`: man pages. Edit the `.txt` files, then run `man/create-man.sh`
  (needs `txt2man`) to rebuild the `.1.in` files.
- `completions/`: tab completion for bash (`larpguess`, `larp`), zsh
  (`_larpguess`) and fish (`larpguess.fish`). `make install` installs them.
